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

#ifndef IMAGELIMITS_H
#define IMAGELIMITS_H

#include <QtGlobal>

namespace ImageLimits {

// Covers come from tags, files and the web, so images that would need an unreasonable amount of memory are not decoded.
constexpr quint32 kMaxDimension = 16384;
constexpr quint64 kMaxPixels = 64ULL * 1024ULL * 1024ULL;

inline bool SizeAllowed(const quint64 width, const quint64 height) {
  return width > 0 && height > 0 && width <= kMaxDimension && height <= kMaxDimension && width * height <= kMaxPixels;
}

}  // namespace ImageLimits

#endif  // IMAGELIMITS_H
