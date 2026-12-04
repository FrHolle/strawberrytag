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

#ifndef JXLIMAGEHANDLER_H
#define JXLIMAGEHANDLER_H

#include <QByteArray>
#include <QVariant>
#include <QImageIOHandler>

class QIODevice;
class QImage;

// Reads the first frame of a JPEG XL file and writes still JPEG XL images with libjxl.
class JxlImageHandler : public QImageIOHandler {
 public:
  explicit JxlImageHandler();

  bool canRead() const override;
  bool read(QImage *image) override;
  bool write(const QImage &image) override;

  bool supportsOption(const ImageOption option) const override;
  QVariant option(const ImageOption option) const override;
  void setOption(const ImageOption option, const QVariant &value) override;

  static bool CanRead(QIODevice *device);

 private:
  int quality_;
};

#endif  // JXLIMAGEHANDLER_H
