/*
 * Strawberry Music Player
 * Copyright 2026, Strawberrytag contributors
 *
 * Strawberry is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Strawberry is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Strawberry.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include <memory>

#include <QtGlobal>
#include <QIODevice>
#include <QByteArray>
#include <QImage>
#include <QSize>
#include <QThread>
#include <QVariant>

#include <avif/avif.h>

#include "core/logging.h"
#include "imagelimits.h"
#include "avifimagehandler.h"

namespace {

constexpr int kDefaultQuality = 80;
// The file type box with the brands is at the start of the file, a few compatible brands fit in this.
constexpr qint64 kPeekSize = 256;

struct DecoderDeleter {
  void operator()(avifDecoder *decoder) const { avifDecoderDestroy(decoder); }
};

struct EncoderDeleter {
  void operator()(avifEncoder *encoder) const { avifEncoderDestroy(encoder); }
};

struct ImageDeleter {
  void operator()(avifImage *image) const { avifImageDestroy(image); }
};

int ThreadCount() {
  return qBound(1, QThread::idealThreadCount(), 8);
}

}  // namespace

AvifImageHandler::AvifImageHandler() : quality_(kDefaultQuality) {}

bool AvifImageHandler::CanRead(QIODevice *device) {

  if (!device) return false;

  const QByteArray header = device->peek(kPeekSize);
  if (header.size() < 12) return false;

  avifROData data;
  data.data = reinterpret_cast<const uint8_t*>(header.constData());
  data.size = static_cast<size_t>(header.size());

  return avifPeekCompatibleFileType(&data) == AVIF_TRUE;

}

bool AvifImageHandler::canRead() const {

  if (CanRead(device())) {
    setFormat("avif");
    return true;
  }

  return false;

}

bool AvifImageHandler::read(QImage *image) {

  if (!image || !device()) return false;

  // The whole file is needed for decoding, an AVIF file is a container with the image data anywhere in it.
  const QByteArray data = device()->readAll();
  if (data.isEmpty()) return false;

  std::unique_ptr<avifDecoder, DecoderDeleter> decoder(avifDecoderCreate());
  if (!decoder) return false;

  decoder->maxThreads = ThreadCount();
  decoder->imageSizeLimit = static_cast<uint32_t>(ImageLimits::kMaxPixels);
  decoder->imageDimensionLimit = ImageLimits::kMaxDimension;
  // Files written by other programs don't always follow the specification exactly, the image is still decoded.
  decoder->strictFlags = AVIF_STRICT_DISABLED;
  decoder->ignoreExif = AVIF_TRUE;
  decoder->ignoreXMP = AVIF_TRUE;

  avifResult result = avifDecoderSetIOMemory(decoder.get(), reinterpret_cast<const uint8_t*>(data.constData()), static_cast<size_t>(data.size()));
  if (result != AVIF_RESULT_OK) {
    qLog(Error) << "Could not read AVIF data:" << avifResultToString(result);
    return false;
  }

  result = avifDecoderParse(decoder.get());
  if (result != AVIF_RESULT_OK) {
    qLog(Error) << "Could not parse AVIF image:" << avifResultToString(result);
    return false;
  }

  result = avifDecoderNextImage(decoder.get());
  if (result != AVIF_RESULT_OK) {
    qLog(Error) << "Could not decode AVIF image:" << avifResultToString(result);
    return false;
  }

  const avifImage *avif_image = decoder->image;
  if (!ImageLimits::SizeAllowed(avif_image->width, avif_image->height)) {
    qLog(Error) << "AVIF image size" << avif_image->width << "x" << avif_image->height << "is not supported";
    return false;
  }

  // The image is converted to 8 bit RGBA directly into the image data, so no second copy of the pixels is needed.
  QImage rgba_image(static_cast<int>(avif_image->width), static_cast<int>(avif_image->height), QImage::Format_RGBA8888);
  if (rgba_image.isNull()) return false;

  avifRGBImage rgb;
  avifRGBImageSetDefaults(&rgb, avif_image);
  rgb.format = AVIF_RGB_FORMAT_RGBA;
  rgb.depth = 8;
  rgb.pixels = rgba_image.bits();
  rgb.rowBytes = static_cast<uint32_t>(rgba_image.bytesPerLine());

  result = avifImageYUVToRGB(avif_image, &rgb);
  if (result != AVIF_RESULT_OK) {
    qLog(Error) << "Could not convert AVIF image:" << avifResultToString(result);
    return false;
  }

  *image = avif_image->alphaPlane ? rgba_image : rgba_image.convertToFormat(QImage::Format_RGB32);

  return true;

}

bool AvifImageHandler::write(const QImage &image) {

  if (image.isNull() || !device()) return false;
  if (!ImageLimits::SizeAllowed(static_cast<quint64>(image.width()), static_cast<quint64>(image.height()))) return false;

  const bool has_alpha = image.hasAlphaChannel();
  const QImage rgb_image = image.convertToFormat(has_alpha ? QImage::Format_RGBA8888 : QImage::Format_RGB888);
  if (rgb_image.isNull()) return false;

  // 4:4:4 keeps the colors of small details in covers, like text, which 4:2:0 blurs, the files are only slightly larger.
  std::unique_ptr<avifImage, ImageDeleter> avif_image(avifImageCreate(static_cast<uint32_t>(rgb_image.width()), static_cast<uint32_t>(rgb_image.height()), 8, AVIF_PIXEL_FORMAT_YUV444));
  if (!avif_image) return false;
  avif_image->colorPrimaries = AVIF_COLOR_PRIMARIES_BT709;
  avif_image->transferCharacteristics = AVIF_TRANSFER_CHARACTERISTICS_SRGB;
  avif_image->matrixCoefficients = AVIF_MATRIX_COEFFICIENTS_BT601;
  avif_image->yuvRange = AVIF_RANGE_FULL;

  avifRGBImage rgb;
  avifRGBImageSetDefaults(&rgb, avif_image.get());
  rgb.format = has_alpha ? AVIF_RGB_FORMAT_RGBA : AVIF_RGB_FORMAT_RGB;
  rgb.depth = 8;
  rgb.pixels = const_cast<uint8_t*>(rgb_image.constBits());
  rgb.rowBytes = static_cast<uint32_t>(rgb_image.bytesPerLine());

  avifResult result = avifImageRGBToYUV(avif_image.get(), &rgb);
  if (result != AVIF_RESULT_OK) {
    qLog(Error) << "Could not convert image for AVIF:" << avifResultToString(result);
    return false;
  }

  std::unique_ptr<avifEncoder, EncoderDeleter> encoder(avifEncoderCreate());
  if (!encoder) return false;
  encoder->maxThreads = ThreadCount();
  encoder->speed = 6;
  encoder->quality = qBound(0, quality_, 100);
  encoder->qualityAlpha = encoder->quality;

  avifRWData output = AVIF_DATA_EMPTY;
  result = avifEncoderWrite(encoder.get(), avif_image.get(), &output);
  if (result != AVIF_RESULT_OK) {
    qLog(Error) << "Could not encode AVIF image:" << avifResultToString(result);
    avifRWDataFree(&output);
    return false;
  }

  const qint64 written = device()->write(reinterpret_cast<const char*>(output.data), static_cast<qint64>(output.size));
  const bool success = written == static_cast<qint64>(output.size);
  avifRWDataFree(&output);

  return success;

}

bool AvifImageHandler::supportsOption(const ImageOption option) const {
  return option == Quality;
}

QVariant AvifImageHandler::option(const ImageOption option) const {

  if (option == Quality) return quality_;

  return QVariant();

}

void AvifImageHandler::setOption(const ImageOption option, const QVariant &value) {

  if (option == Quality) {
    const int quality = value.toInt();
    // Qt passes -1 when no quality is set.
    quality_ = quality < 0 ? kDefaultQuality : qMin(quality, 100);
  }

}
