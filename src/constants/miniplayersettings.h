/*
 * Strawberry Music Player
 * Copyright 2026, Strawberrytag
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

#ifndef MINIPLAYERSETTINGS_H
#define MINIPLAYERSETTINGS_H

namespace MiniPlayerSettings {

constexpr char kSettingsGroup[] = "MiniPlayer";

// The mini player has its own analyzer type and framerate, the moodbar colors are shared with the main analyzer.
constexpr char kAnalyzerSettingsGroup[] = "MiniPlayerAnalyzer";

constexpr char kShowCover[] = "show_cover";
constexpr char kShowTitle[] = "show_title";
constexpr char kShowArtist[] = "show_artist";
constexpr char kShowAlbum[] = "show_album";
constexpr char kShowButtons[] = "show_buttons";
constexpr char kShowAnalyzer[] = "show_analyzer";
constexpr char kStayOnTop[] = "stay_on_top";
constexpr char kShowWhenMinimized[] = "show_when_minimized";
constexpr char kOpacity[] = "opacity";
constexpr char kAnalyzerBelow[] = "analyzer_below";
constexpr char kBackgroundOpacity[] = "background_opacity";
constexpr char kShowLyrics[] = "show_lyrics";
constexpr char kGeometry[] = "geometry";
constexpr char kShape[] = "shape";
constexpr char kSpinCover[] = "spin_cover";

// The outline of the mini player: a rectangle, or a drop with a round head for the cover and a wide belly for the analyzer.
constexpr int kShapeRectangle = 0;
constexpr int kShapeDrop = 1;

constexpr bool kDefaultShowCover = true;
constexpr bool kDefaultShowTitle = true;
constexpr bool kDefaultShowArtist = true;
constexpr bool kDefaultShowAlbum = false;
constexpr bool kDefaultShowButtons = false;
constexpr bool kDefaultShowAnalyzer = true;
constexpr bool kDefaultStayOnTop = true;
constexpr bool kDefaultShowWhenMinimized = false;
constexpr int kDefaultOpacity = 100;
constexpr bool kDefaultAnalyzerBelow = false;
constexpr int kDefaultBackgroundOpacity = 100;
constexpr bool kDefaultShowLyrics = false;
constexpr int kDefaultShape = kShapeRectangle;
constexpr bool kDefaultSpinCover = true;

}  // namespace MiniPlayerSettings

#endif  // MINIPLAYERSETTINGS_H
