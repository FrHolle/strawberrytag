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
#include <cmath>
#include <vector>

#include <QtGlobal>
#include <QIODevice>
#include <QByteArray>
#include <QImage>
#include <QThread>
#include <QVariant>

#include <jxl/decode.h>
#include <jxl/encode.h>
#include <jxl/thread_parallel_runner.h>

#include "core/logging.h"
#include "imagelimits.h"
#include "jxlimagehandler.h"

namespace {

constexpr int kDefaultQuality = 90;
// The signature of a bare codestream is 2 bytes, the one of a container 12 bytes.
constexpr qint64 kPeekSize = 12;
constexpr size_t kOutputChunkSize = 64 * 1024;

struct DecoderDeleter {
  void operator()(JxlDecoder *decoder) const { JxlDecoderDestroy(decoder); }
};

struct EncoderDeleter {
  void operator()(JxlEncoder *encoder) const { JxlEncoderDestroy(encoder); }
};

struct RunnerDeleter {
  void operator()(void *runner) const { JxlThreadParallelRunnerDestroy(runner); }
};

using RunnerPtr = std::unique_ptr<void, RunnerDeleter>;

RunnerPtr CreateRunner() {
  return RunnerPtr(JxlThreadParallelRunnerCreate(nullptr, static_cast<size_t>(qBound(1, QThread::idealThreadCount(), 8))));
}

// The same mapping of quality to distance as the cjxl tool, quality 100 is lossless.
float DistanceFromQuality(const int quality) {

  if (quality >= 100) return 0.0F;
  if (quality >= 30) return 0.1F + static_cast<float>(100 - quality) * 0.09F;

  return 6.4F + static_cast<float>(std::pow(2.5, (30 - quality) / 5.0)) / 6.25F;

}

}  // namespace

JxlImageHandler::JxlImageHandler() : quality_(kDefaultQuality) {}

bool JxlImageHandler::CanRead(QIODevice *device) {

  if (!device) return false;

  const QByteArray header = device->peek(kPeekSize);
  if (header.size() < 2) return false;

  const JxlSignature signature = JxlSignatureCheck(reinterpret_cast<const uint8_t*>(header.constData()), static_cast<size_t>(header.size()));

  return signature == JXL_SIG_CODESTREAM || signature == JXL_SIG_CONTAINER;

}

bool JxlImageHandler::canRead() const {

  if (CanRead(device())) {
    setFormat("jxl");
    return true;
  }

  return false;

}

bool JxlImageHandler::read(QImage *image) {

  if (!image || !device()) return false;

  const QByteArray data = device()->readAll();
  if (data.isEmpty()) return false;

  std::unique_ptr<JxlDecoder, DecoderDeleter> decoder(JxlDecoderCreate(nullptr));
  if (!decoder) return false;

  RunnerPtr runner = CreateRunner();
  if (runner && JxlDecoderSetParallelRunner(decoder.get(), JxlThreadParallelRunner, runner.get()) != JXL_DEC_SUCCESS) {
    return false;
  }

  if (JxlDecoderSubscribeEvents(decoder.get(), JXL_DEC_BASIC_INFO | JXL_DEC_FULL_IMAGE) != JXL_DEC_SUCCESS) {
    return false;
  }

  if (JxlDecoderSetInput(decoder.get(), reinterpret_cast<const uint8_t*>(data.constData()), static_cast<size_t>(data.size())) != JXL_DEC_SUCCESS) {
    return false;
  }
  JxlDecoderCloseInput(decoder.get());

  JxlBasicInfo info{};
  QImage rgba_image;
  JxlPixelFormat pixel_format = { 4, JXL_TYPE_UINT8, JXL_NATIVE_ENDIAN, 0 };

  for (;;) {
    const JxlDecoderStatus status = JxlDecoderProcessInput(decoder.get());
    switch (status) {
      case JXL_DEC_BASIC_INFO:{
        if (JxlDecoderGetBasicInfo(decoder.get(), &info) != JXL_DEC_SUCCESS) return false;
        if (!ImageLimits::SizeAllowed(info.xsize, info.ysize)) {
          qLog(Error) << "JPEG XL image size" << info.xsize << "x" << info.ysize << "is not supported";
          return false;
        }
        break;
      }
      case JXL_DEC_NEED_IMAGE_OUT_BUFFER:{
        // The orientation is applied by the decoder, so the size of the output can be swapped compared to the basic info.
        size_t buffer_size = 0;
        if (rgba_image.isNull()) {
          const bool swapped = info.orientation >= JXL_ORIENT_TRANSPOSE;
          const int width = static_cast<int>(swapped ? info.ysize : info.xsize);
          const int height = static_cast<int>(swapped ? info.xsize : info.ysize);
          rgba_image = QImage(width, height, QImage::Format_RGBA8888);
          if (rgba_image.isNull()) return false;
          pixel_format.align = static_cast<size_t>(rgba_image.bytesPerLine());
        }
        if (JxlDecoderImageOutBufferSize(decoder.get(), &pixel_format, &buffer_size) != JXL_DEC_SUCCESS) return false;
        if (buffer_size > static_cast<size_t>(rgba_image.sizeInBytes())) {
          qLog(Error) << "JPEG XL image buffer size" << buffer_size << "does not match the image";
          return false;
        }
        if (JxlDecoderSetImageOutBuffer(decoder.get(), &pixel_format, rgba_image.bits(), buffer_size) != JXL_DEC_SUCCESS) return false;
        break;
      }
      case JXL_DEC_FULL_IMAGE:
        // Only the first frame of an animation is used.
        if (rgba_image.isNull()) return false;
        *image = info.alpha_bits > 0 ? rgba_image : rgba_image.convertToFormat(QImage::Format_RGB32);
        return true;
      case JXL_DEC_SUCCESS:
        return false;
      case JXL_DEC_NEED_MORE_INPUT:
        qLog(Error) << "JPEG XL data is truncated";
        return false;
      case JXL_DEC_ERROR:
      default:
        qLog(Error) << "Could not decode JPEG XL image";
        return false;
    }
  }

}

bool JxlImageHandler::write(const QImage &image) {

  if (image.isNull() || !device()) return false;
  if (!ImageLimits::SizeAllowed(static_cast<quint64>(image.width()), static_cast<quint64>(image.height()))) return false;

  const bool has_alpha = image.hasAlphaChannel();
  const QImage rgb_image = image.convertToFormat(has_alpha ? QImage::Format_RGBA8888 : QImage::Format_RGB888);
  if (rgb_image.isNull()) return false;

  std::unique_ptr<JxlEncoder, EncoderDeleter> encoder(JxlEncoderCreate(nullptr));
  if (!encoder) return false;

  RunnerPtr runner = CreateRunner();
  if (runner && JxlEncoderSetParallelRunner(encoder.get(), JxlThreadParallelRunner, runner.get()) != JXL_ENC_SUCCESS) {
    return false;
  }

  const bool lossless = quality_ >= 100;

  JxlBasicInfo info;
  JxlEncoderInitBasicInfo(&info);
  info.xsize = static_cast<uint32_t>(rgb_image.width());
  info.ysize = static_cast<uint32_t>(rgb_image.height());
  info.bits_per_sample = 8;
  info.num_color_channels = 3;
  info.alpha_bits = has_alpha ? 8 : 0;
  info.num_extra_channels = has_alpha ? 1 : 0;
  info.uses_original_profile = lossless ? JXL_TRUE : JXL_FALSE;
  if (JxlEncoderSetBasicInfo(encoder.get(), &info) != JXL_ENC_SUCCESS) return false;

  JxlColorEncoding color_encoding;
  JxlColorEncodingSetToSRGB(&color_encoding, JXL_FALSE);
  if (JxlEncoderSetColorEncoding(encoder.get(), &color_encoding) != JXL_ENC_SUCCESS) return false;

  JxlEncoderFrameSettings *frame_settings = JxlEncoderFrameSettingsCreate(encoder.get(), nullptr);
  if (!frame_settings) return false;
  JxlEncoderFrameSettingsSetOption(frame_settings, JXL_ENC_FRAME_SETTING_EFFORT, 7);
  if (lossless) {
    if (JxlEncoderSetFrameLossless(frame_settings, JXL_TRUE) != JXL_ENC_SUCCESS) return false;
  }
  else if (JxlEncoderSetFrameDistance(frame_settings, DistanceFromQuality(quality_)) != JXL_ENC_SUCCESS) {
    return false;
  }

  // The rows of the image data are padded, the encoder gets the padding as alignment.
  const size_t channels = has_alpha ? 4 : 3;
  const JxlPixelFormat pixel_format = { static_cast<uint32_t>(channels), JXL_TYPE_UINT8, JXL_NATIVE_ENDIAN, static_cast<size_t>(rgb_image.bytesPerLine()) };
  const size_t data_size = static_cast<size_t>(rgb_image.bytesPerLine()) * static_cast<size_t>(rgb_image.height() - 1) + static_cast<size_t>(rgb_image.width()) * channels;
  if (JxlEncoderAddImageFrame(frame_settings, &pixel_format, rgb_image.constBits(), data_size) != JXL_ENC_SUCCESS) {
    qLog(Error) << "Could not add image to JPEG XL encoder";
    return false;
  }
  JxlEncoderCloseInput(encoder.get());

  std::vector<uint8_t> output(kOutputChunkSize);
  uint8_t *next_out = output.data();
  size_t avail_out = output.size();
  JxlEncoderStatus status = JXL_ENC_NEED_MORE_OUTPUT;
  while (status == JXL_ENC_NEED_MORE_OUTPUT) {
    status = JxlEncoderProcessOutput(encoder.get(), &next_out, &avail_out);
    if (status == JXL_ENC_NEED_MORE_OUTPUT) {
      const size_t offset = static_cast<size_t>(next_out - output.data());
      output.resize(output.size() + kOutputChunkSize);
      next_out = output.data() + offset;
      avail_out = output.size() - offset;
    }
  }
  if (status != JXL_ENC_SUCCESS) {
    qLog(Error) << "Could not encode JPEG XL image";
    return false;
  }
  output.resize(static_cast<size_t>(next_out - output.data()));

  return device()->write(reinterpret_cast<const char*>(output.data()), static_cast<qint64>(output.size())) == static_cast<qint64>(output.size());

}

bool JxlImageHandler::supportsOption(const ImageOption option) const {
  return option == Quality;
}

QVariant JxlImageHandler::option(const ImageOption option) const {

  if (option == Quality) return quality_;

  return QVariant();

}

void JxlImageHandler::setOption(const ImageOption option, const QVariant &value) {

  if (option == Quality) {
    const int quality = value.toInt();
    // Qt passes -1 when no quality is set.
    quality_ = quality < 0 ? kDefaultQuality : qMin(quality, 100);
  }

}
