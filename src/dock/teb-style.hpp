/*
 * Total Effect Bundle - dock design tokens.
 *
 * Ported from 503_bad_studio (plugin/ui/Theme.h, docs/mock/hub_mock.html):
 * a light "sherbet" palette, light red = selected / active / attention,
 * light yellow = hover / connected / pending, category colours as
 * {face, ink} pairs where text on a face always uses its ink (>= 4.5:1).
 */
#pragma once

#include <QColor>
#include <QString>

namespace teb::style {

// Base palette
inline const char *const iconFamily = "TEB Icons"; // data/icons/teb-icons.ttf
inline const QColor base{0xFF, 0xFF, 0xFF};        // rackBase
inline const QColor sub{0xF7, 0xF6, 0xF3};         // rackSub
inline const QColor line{0xE6, 0xE3, 0xDC};        // rackLine
inline const QColor outside{0xEC, 0xEA, 0xE5};     // outside
inline const QColor ink{0x3A, 0x3A, 0x40};         // ink
inline const QColor inkSoft{0x6B, 0x6B, 0x74};     // inkSoft, darkened for >= 4.5:1 at 11px (503 TextStyle rule)
inline const QColor red{0xF2, 0xA7, 0xA0};         // accentRed
inline const QColor redInk{0xC9, 0x56, 0x4B};      // accentRedInk
inline const QColor redBg{0xFB, 0xE3, 0xE0};       // failed / blocked pill
inline const QColor yellow{0xF6, 0xE3, 0xA1};      // accentYellow
inline const QColor yellowDeep{0xE9, 0xCF, 0x7C};  // accentYellowDeep
inline const QColor ok{0x2E, 0x6B, 0x4F};          // hub ok
inline const QColor okBg{0xBD, 0xE8, 0xD0};        // hub okBg
inline const QColor pendingBg{0xFF, 0xF8, 0xE3};   // hub pendingBg

// Category colours {face, ink}
struct Cat {
	QColor face;
	QColor ink;
};
inline const Cat catUtility{{0xE4, 0xE6, 0xEA}, {0x4A, 0x4E, 0x57}};
inline const Cat catDynamics{{0xBC, 0xD9, 0xF2}, {0x2F, 0x5D, 0x86}};
inline const Cat catEq{{0xBD, 0xE8, 0xD0}, {0x2E, 0x6B, 0x4F}};
inline const Cat catColor{{0xF9, 0xCD, 0xB0}, {0x8A, 0x4B, 0x26}};
inline const Cat catStereo{{0xE2, 0xC6, 0xEC}, {0x6A, 0x3D, 0x7A}};
inline const Cat catSpace{{0xC9, 0xCD, 0xF2}, {0x3E, 0x45, 0x90}};
inline const Cat catMaster{{0xDD, 0xED, 0xB0}, {0x5A, 0x6B, 0x1F}};
inline const Cat catSun{{0xF6, 0xE3, 0xA1}, {0x7A, 0x5B, 0x12}};

// Sizes
constexpr int headerH = 48;
constexpr int tabH = 38;
constexpr int pad = 12;
constexpr int gap = 8;
constexpr int radius = 10;
constexpr int cardMin = 130;
constexpr int cardMax = 210;

inline QString fontStack()
{
	return QStringLiteral("\"Segoe UI\", \"Yu Gothic UI\", \"Meiryo UI\", \"Meiryo\", sans-serif");
}

// Stylesheet for the dock's own widgets (scoped by object names so OBS's
// theme is left alone outside the dock).
inline QString dockQss()
{
	return QStringLiteral(R"(
#tebRoot { background: #F7F6F3; }
#tebRoot QWidget { font-family: %1; color: #3A3A40; }
#tebHeader { background: #FFFFFF; border-bottom: 1px solid #E6E3DC; }
#tebTitle { font-size: 14px; font-weight: 600; }
#tebSubtitle { font-size: 11px; color: #6B6B74; }
#tebScroll, #tebScroll > QWidget > QWidget { background: #F7F6F3; border: none; }
#tebSection { font-size: 12px; font-weight: 600; color: #6B6B74; padding: 6px 2px 0 2px; }
#tebHint { font-size: 11.5px; color: #6B6B74; }
#tebSearch { background: #FFFFFF; border: 1px solid #E6E3DC; border-radius: 7px; padding: 5px 9px; font-size: 12.5px; }
#tebSearch:focus { border: 1px solid #E9CF7C; }
QPushButton#tebButton { background: #FFFFFF; border: 1px solid #E6E3DC; border-radius: 7px; padding: 6px 12px; font-size: 12.5px; }
QPushButton#tebButton:hover { background: #F7F6F3; }
QPushButton#tebButtonInk { background: #3A3A40; color: #FFFFFF; border: none; border-radius: 7px; padding: 6px 12px; font-size: 12.5px; }
QPushButton#tebButtonInk:hover { background: #4D4D54; }
QPushButton#tebButtonInk:disabled { background: #B9B9BF; }
#tebBox { background: #FFFFFF; border: 1px solid #E6E3DC; border-radius: 10px; }
#tebBoxTitle { font-size: 11.5px; font-weight: 600; color: #6B6B74; }
#tebRowTitle { font-size: 13px; }
#tebRowSub { font-size: 11.5px; color: #6B6B74; }
#tebHelpText { font-size: 12px; color: #3A3A40; }
QScrollBar:vertical { background: transparent; width: 8px; margin: 2px; }
QScrollBar::handle:vertical { background: #E6E3DC; border-radius: 3px; min-height: 24px; }
QScrollBar::handle:vertical:hover { background: #E9CF7C; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; }
QToolTip { background: #FFFFFF; color: #3A3A40; border: 1px solid #E6E3DC; padding: 4px; }
)")
		.arg(fontStack());
}

} // namespace teb::style
