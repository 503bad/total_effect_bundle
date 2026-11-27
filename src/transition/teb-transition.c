/*
 * Total Effect Bundle - scene transitions based on the landscape "レイアウト"
 * effects of short_edit_b (Beat Grammar music families, glass, film).
 *
 * One generic OBS transition implementation driven by a table: every kind has
 * its own source id, shader (data/transition/effects/tr_*.effect) and the few
 * settings that matter for it. The shaders get both scenes as linear textures,
 * the progress 0..1 and the scene palette; everything they add is zero at the
 * ends, so prog 0 is exactly scene A and prog 1 exactly scene B.
 */
#include <obs-module.h>
#include <graphics/graphics.h>
#include <graphics/vec2.h>
#include <graphics/vec4.h>
#include <util/platform.h>
#include <util/dstr.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "teb-catalog.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

/* ------------------------------------------------------------- kinds */

#define TR_MAX_VARIANTS 4

struct tr_kind {
	const char *id;        /* OBS source id */
	const char *name_key;  /* display name */
	const char *effect;    /* shader file under effects/ */
	const char *variant_label;
	int n_variants;
	const char *variants[TR_MAX_VARIANTS];
	const char *style_label; /* second list -> opt.y (exclusive with count) */
	int n_styles;
	const char *styles[TR_MAX_VARIANTS];
	const char *count_label; /* int slider -> opt.y */
	const char *count_suffix; /* locale key of the unit */
	int count_min, count_max, count_def;
	bool duo_def;
	float cut_at;            /* progress of the cut point (< 0: computed) */
	int cut_def;             /* default cut accent style */
	const char *palette_def;
	int finish_def;
};

static const struct tr_kind k_kinds[] = {
	{"teb_tr_iris", "Tr.Iris", "tr_iris.effect", "Tr.Path", 3,
	 {"Tr.Var.Iris.Drift", "Tr.Var.Iris.Orbit", "Tr.Var.Iris.Climb"}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0,
	 true, 0.48f, 1, "slate", 60},
	{"teb_tr_aperture", "Tr.Aperture", "tr_aperture.effect", "Tr.Window", 4,
	 {"Tr.Var.Ap.Left", "Tr.Var.Ap.Right", "Tr.Var.Ap.Low", "Tr.Var.Ap.Center"}, NULL, 0, {NULL}, NULL, NULL, 0, 0,
	 0, true, 0.48f, 4, "bone", 60},
	{"teb_tr_slice", "Tr.Slice", "tr_slice.effect", "Tr.Direction", 2, {"Tr.Var.Vertical", "Tr.Var.Horizontal"},
	 NULL, 0, {NULL}, "Tr.Count.Strips", "Tr.Unit.Strips", 3, 14, 7, true, 0.5f, 2, "petrol", 60},
	{"teb_tr_bands", "Tr.Bands", "tr_bands.effect", NULL, 0, {NULL}, NULL, 0, {NULL}, "Tr.Count.Bands", "Tr.Unit.Strips", 3, 5,
	 4, true, 0.45f, 1, "mint", 60},
	{"teb_tr_grid", "Tr.Grid", "tr_grid.effect", "Tr.Module", 3,
	 {"Tr.Var.Grid.Mid", "Tr.Var.Grid.Fine", "Tr.Var.Grid.Coarse"}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0, true, 0.5f, 3,
	 "sand", 60},
	{"teb_tr_droste", "Tr.Droste", "tr_droste.effect", "Tr.Vanish", 3,
	 {"Tr.Var.Droste.Low", "Tr.Var.Droste.Center", "Tr.Var.Droste.Left"}, NULL, 0, {NULL}, "Tr.Count.Levels", "Tr.Unit.Levels",
	 1, 3, 2, true, -1.0f, 1, "oxblood", 60},
	{"teb_tr_stack", "Tr.Stack", "tr_stack.effect", "Tr.Row", 3,
	 {"Tr.Var.Row.Lower", "Tr.Var.Row.Center", "Tr.Var.Row.Upper"}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0, true, 0.5f, 4,
	 "cobalt", 60},
	{"teb_tr_rule", "Tr.Rule", "tr_rule.effect", "Tr.Axis", 2, {"Tr.Var.Rule.H", "Tr.Var.Rule.V"}, NULL, 0, {NULL},
	 NULL, NULL, 0, 0, 0, true, 0.46f, 2, "noir", 60},
	{"teb_tr_calibre", "Tr.Calibre", "tr_shatter.effect", "Tr.Shot", 4,
	 {"Tr.Var.Cal.One", "Tr.Var.Cal.Double", "Tr.Var.Cal.Shock", "Tr.Var.Cal.Through"}, NULL, 0, {NULL}, NULL, NULL, 0, 0,
	 0, false, 0.36f, 0, "steel", 40},
	{"teb_tr_film", "Tr.Film", "tr_film.effect", "Tr.Roll", 2, {"Tr.Var.Film.Up", "Tr.Var.Film.Down"}, "Tr.Transport", 4,
	 {"Tr.Var.Film.Roll", "Tr.Var.Film.Freeze", "Tr.Var.Film.FF", "Tr.Var.Film.Step"}, NULL, NULL, 0, 0, 0, false, 0.5f, 0,
	 "espresso", 100},
	{"teb_tr_knockout", "Tr.Knockout", "tr_knockout.effect", "Tr.WordSize", 2, {"Tr.Var.Ko.Line", "Tr.Var.Ko.Bleed"},
	 NULL, 0, {NULL}, NULL, NULL, 0, 0, 0, true, 0.5f, 1, "bone", 60},
	{"teb_tr_count", "Tr.BeatCount", "tr_count.effect", "Tr.Numeral", 2, {"Tr.Var.Num.Low", "Tr.Var.Num.Center"}, NULL,
	 0, {NULL}, NULL, NULL, 0, 0, 0, true, 0.5f, 1, "slate", 60},
	{"teb_tr_beatsplit", "Tr.BeatSplit", "tr_beatsplit.effect", "Tr.Axis", 2, {"Tr.Var.Split.V", "Tr.Var.Split.H"},
	 NULL, 0, {NULL}, NULL, NULL, 0, 0, 0, true, 0.4f, 1, "slate", 60},
	{"teb_tr_reframe", "Tr.Reframe", "tr_reframe.effect", "Tr.Window", 2,
	 {"Tr.Var.Reframe.Left", "Tr.Var.Reframe.Full"}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0, true, 0.5f, 3, "noir", 60},
	{"teb_tr_marquee", "Tr.Marquee", "tr_marquee.effect", "Tr.Layout", 3,
	 {"Tr.Var.Marquee.Rows", "Tr.Var.Marquee.Column", "Tr.Var.Marquee.Edge"}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0,
	 true, 0.5f, 3, "mustard", 60},
	{"teb_tr_quad", "Tr.Quad", "tr_quad.effect", NULL, 0, {NULL}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0, true, 0.5f, 2,
	 "paper", 60},
	{"teb_tr_deck", "Tr.Deck", "tr_deck.effect", "Tr.Deal", 2, {"Tr.Var.Deal.Left", "Tr.Var.Deal.Right"}, NULL, 0,
	 {NULL}, NULL, NULL, 0, 0, 0, true, 0.42f, 1, "sand", 60},
	{"teb_tr_blinds", "Tr.Blinds", "tr_blinds.effect", "Tr.Direction", 2, {"Tr.Var.Vertical", "Tr.Var.Horizontal"},
	 NULL, 0, {NULL}, "Tr.Count.Slats", "Tr.Unit.Slats", 6, 24, 12, true, 0.48f, 4, "petrol", 60},
	{"teb_tr_misreg", "Tr.Misreg", "tr_misreg.effect", "Tr.Plate", 3,
	 {"Tr.Var.Plate.Accent", "Tr.Var.Plate.RGB", "Tr.Var.Plate.Block"}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0, true, 0.5f,
	 1, "oxblood", 60},
	{"teb_tr_scope", "Tr.Scope", "tr_scope.effect", "Tr.Trace", 2, {"Tr.Var.Trace.Wave", "Tr.Var.Trace.Bars"}, NULL, 0,
	 {NULL}, NULL, NULL, 0, 0, 0, true, 0.62f, 2, "mint", 60},
	{"teb_tr_sequencer", "Tr.Sequencer", "tr_sequencer.effect", "Tr.Order", 3,
	 {"Tr.Var.Order.Rows", "Tr.Var.Order.Snake", "Tr.Var.Order.Columns"}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0, true,
	 0.5f, 3, "cobalt", 60},
	{"teb_tr_barwipe", "Tr.BarWipe", "tr_barwipe.effect", "Tr.From", 4,
	 {"Tr.Var.From.Bottom", "Tr.Var.From.Top", "Tr.Var.From.Left", "Tr.Var.From.Right"}, NULL, 0, {NULL}, NULL, NULL, 0,
	 0, 0, true, 0.3f, 1, "steel", 60},
	{"teb_tr_zoomcut", "Tr.ZoomCut", "tr_zoomcut.effect", NULL, 0, {NULL}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0, true,
	 0.49f, 2, "slate", 60},
	{"teb_tr_aspect", "Tr.Aspect", "tr_aspect.effect", "Tr.Bars", 2, {"Tr.Var.Bars.Letter", "Tr.Var.Bars.Pillar"}, NULL,
	 0, {NULL}, NULL, NULL, 0, 0, 0, true, 0.57f, 4, "noir", 60},
	{"teb_tr_onebit", "Tr.OneBit", "tr_onebit.effect", "Tr.OneBitLayout", 2, {"Tr.Var.OneBit.Frame", "Tr.Var.OneBit.Slots"},
	 NULL, 0, {NULL}, NULL, NULL, 0, 0, 0, false, 0.5f, 1, "paper", 60},
	{"teb_tr_scanband", "Tr.ScanBand", "tr_scanband.effect", "Tr.Direction", 3,
	 {"Tr.Var.Scan.Down", "Tr.Var.Scan.Up", "Tr.Var.Scan.Across"}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0, true, 0.5f, 2,
	 "graphite", 60},

	{"teb_tr_th_clock", "Tr.ThClock", "tr_th_clock.effect", "Tr.ThMotion", 3,
	 {"Tr.Var.ThClock.Sweep", "Tr.Var.ThClock.Rings", "Tr.Var.ThClock.Ruler"}, NULL, 0, {NULL}, "Tr.Count.Ticks", "Tr.Unit.Ticks",
	 2, 12, 4, true, 0.5f, 1, "bone", 60},
	{"teb_tr_th_gothic", "Tr.ThGothic", "tr_th_gothic.effect", "Tr.ThMotion", 3,
	 {"Tr.Var.ThGothic.Spire", "Tr.Var.ThGothic.Mirror", "Tr.Var.ThGothic.Stretch"}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0,
	 true, 0.5f, 3, "oxblood", 60},
	{"teb_tr_th_swing", "Tr.ThSwing", "tr_th_swing.effect", "Tr.ThMotion", 4,
	 {"Tr.Var.ThSwing.Offbeat", "Tr.Var.ThSwing.Pendulum", "Tr.Var.ThSwing.Walking", "Tr.Var.ThSwing.Call"}, NULL, 0, {NULL},
	 NULL, NULL, 0, 0, 0, true, 0.53f, 3, "cobalt", 60},
	{"teb_tr_th_steampunk", "Tr.ThSteampunk", "tr_th_steampunk.effect", "Tr.ThMotion", 4,
	 {"Tr.Var.ThSteam.Gear", "Tr.Var.ThSteam.Crank", "Tr.Var.ThSteam.Pressure", "Tr.Var.ThSteam.Ratchet"}, NULL, 0, {NULL},
	 NULL, NULL, 0, 0, 0, true, 0.5f, 3, "espresso", 70},
	{"teb_tr_th_heavy", "Tr.ThHeavy", "tr_th_heavy.effect", "Tr.ThMotion", 3,
	 {"Tr.Var.ThHeavy.Blade", "Tr.Var.ThHeavy.Crush", "Tr.Var.ThHeavy.Feedback"}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0,
	 true, 0.5f, 2, "noir", 60},
	{"teb_tr_th_hardrock", "Tr.ThHardrock", "tr_th_hardrock.effect", "Tr.ThMotion", 3,
	 {"Tr.Var.ThRock.Drop", "Tr.Var.ThRock.Speaker", "Tr.Var.ThRock.Wipe"}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0,
	 true, 0.45f, 4, "mustard", 50},
	{"teb_tr_th_rugged", "Tr.ThRugged", "tr_th_rugged.effect", "Tr.ThMotion", 3,
	 {"Tr.Var.ThRugged.Spray", "Tr.Var.ThRugged.Hazard", "Tr.Var.ThRugged.Stamp"}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0,
	 true, 0.5f, 1, "slate", 70},
	{"teb_tr_th_news", "Tr.ThNews", "tr_th_news.effect", "Tr.ThMotion", 4,
	 {"Tr.Var.ThNews.Extra", "Tr.Var.ThNews.Press", "Tr.Var.ThNews.Halftone", "Tr.Var.ThNews.Linotype"}, NULL, 0, {NULL},
	 NULL, NULL, 0, 0, 0, true, 0.5f, 3, "paper", 70},
	{"teb_tr_th_cyber", "Tr.ThCyber", "tr_th_cyber.effect", "Tr.ThMotion", 3,
	 {"Tr.Var.ThCyber.Scan", "Tr.Var.ThCyber.Stream", "Tr.Var.ThCyber.Lockon"}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0,
	 true, 0.5f, 2, "graphite", 50},
	{"teb_tr_th_metal", "Tr.ThMetal", "tr_th_metal.effect", "Tr.ThMotion", 4,
	 {"Tr.Var.ThMetal.Chrome", "Tr.Var.ThMetal.Press", "Tr.Var.ThMetal.Lathe", "Tr.Var.ThMetal.Laser"}, NULL, 0, {NULL},
	 NULL, NULL, 0, 0, 0, true, 0.45f, 3, "steel", 50},
	{"teb_tr_fl_shape", "Tr.FlShape", "tr_fl_shape.effect", "Tr.ShapePair", 4,
	 {"Tr.Var.FlShape.Mixed", "Tr.Var.FlShape.CircleSquare", "Tr.Var.FlShape.PillArch", "Tr.Var.FlShape.TriCircle"}, NULL, 0, {NULL},
	 "Tr.Count.FlCells", "Tr.Unit.FlPcs", 2, 9, 5, false, 0.42f, 3, "sand", 40},
	{"teb_tr_fl_paper", "Tr.FlPaper", "tr_fl_paper.effect", "Tr.TearGrid", 3,
	 {"Tr.Var.FlPaper.Mid", "Tr.Var.FlPaper.Coarse", "Tr.Var.FlPaper.Fine"}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0,
	 false, 0.46f, 3, "bone", 40},
	{"teb_tr_fl_dots", "Tr.FlDots", "tr_fl_dots.effect", "Tr.DotShape", 2, {"Tr.Var.FlDots.Round", "Tr.Var.FlDots.Square"},
	 NULL, 0, {NULL}, "Tr.Count.FlDotSize", "Tr.Unit.FlPx", 24, 90, 54, false, 0.5f, 3, "paper", 40},
	{"teb_tr_fl_orbit", "Tr.FlOrbit", "tr_fl_orbit.effect", "Tr.OrbitStyle", 4,
	 {"Tr.Var.FlOrbit.CwWin", "Tr.Var.FlOrbit.CcwWin", "Tr.Var.FlOrbit.CwThumb", "Tr.Var.FlOrbit.CcwThumb"}, NULL, 0, {NULL},
	 NULL, NULL, 0, 0, 0, false, 0.42f, 1, "cobalt", 40},
	{"teb_tr_fl_columns", "Tr.FlColumns", "tr_fl_columns.effect", "Tr.ColumnStyle", 4,
	 {"Tr.Var.FlCol.SquareWin", "Tr.Var.FlCol.RoundWin", "Tr.Var.FlCol.SquareRise", "Tr.Var.FlCol.RoundRise"}, NULL, 0, {NULL},
	 "Tr.Count.FlColumns", "Tr.Unit.Strips", 5, 20, 11, false, 0.42f, 4, "mustard", 40},
	{"teb_tr_fl_window", "Tr.FlWindow", "tr_fl_window.effect", "Tr.ShapeSeq", 4,
	 {"Tr.Var.FlWin.Morph", "Tr.Var.FlWin.Frame", "Tr.Var.FlWin.Opening", "Tr.Var.FlWin.Aperture"}, NULL, 0, {NULL},
	 NULL, NULL, 0, 0, 0, false, 0.42f, 3, "oxblood", 40},
	{"teb_tr_fl_puzzle", "Tr.FlPuzzle", "tr_fl_puzzle.effect", "Tr.PuzzleGrid", 3,
	 {"Tr.Var.FlPuz.Mid", "Tr.Var.FlPuz.Coarse", "Tr.Var.FlPuz.Fine"}, "Tr.Corner", 2,
	 {"Tr.Var.Corner.Square", "Tr.Var.Corner.Round"}, NULL, NULL, 0, 0, 0, false, 0.5f, 1, "mint", 40},
	{"teb_tr_fl_rain", "Tr.FlRain", "tr_fl_rain.effect", "Tr.RainGrid", 3,
	 {"Tr.Var.FlRain.Mid", "Tr.Var.FlRain.Coarse", "Tr.Var.FlRain.Fine"}, "Tr.Corner", 2,
	 {"Tr.Var.Corner.Square", "Tr.Var.Corner.Round"}, NULL, NULL, 0, 0, 0, false, 0.4f, 3, "petrol", 40},
	{"teb_tr_fl_tilt", "Tr.FlTilt", "tr_fl_tilt.effect", "Tr.TiltStyle", 4,
	 {"Tr.Var.FlTilt.UpCarry", "Tr.Var.FlTilt.DownCarry", "Tr.Var.FlTilt.UpWin", "Tr.Var.FlTilt.DownWin"}, NULL, 0, {NULL},
	 "Tr.Count.Bands", "Tr.Unit.Strips", 3, 9, 6, false, 0.26f, 2, "espresso", 40},
	{"teb_tr_tl_truchet", "Tr.TlTruchet", "tr_tl_truchet.effect", "Tr.TruchetMode", 2,
	 {"Tr.Var.TlTru.Tiles", "Tr.Var.TlTru.Arcs"}, NULL, 0, {NULL}, "Tr.Count.TlColumns", "Tr.Unit.TlCols", 4, 12, 7,
	 true, 0.4f, 1, "bone", 50},
	{"teb_tr_tl_construct", "Tr.TlConstruct", "tr_tl_construct.effect", "Tr.ShapePair", 4,
	 {"Tr.Var.TlCon.CircleHex", "Tr.Var.TlCon.SquareDiamond", "Tr.Var.TlCon.HexCircle", "Tr.Var.TlCon.DiamondSquare"}, NULL, 0,
	 {NULL}, NULL, NULL, 0, 0, 0, true, 0.5f, 3, "paper", 50},
	{"teb_tr_tl_split", "Tr.TlSplit", "tr_tl_split.effect", "Tr.SplitPair", 2,
	 {"Tr.Var.TlSplit.SquareTri", "Tr.Var.TlSplit.CircleSquare"}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0,
	 true, 0.43f, 4, "mint", 50},
	{"teb_tr_tl_checker", "Tr.TlChecker", "tr_tl_checker.effect", "Tr.CheckerMode", 2,
	 {"Tr.Var.TlChk.Checker", "Tr.Var.TlChk.Build"}, NULL, 0, {NULL}, "Tr.Count.TlColumns", "Tr.Unit.TlCols", 4, 12, 6,
	 true, 0.42f, 1, "sand", 50},
	{"teb_tr_tl_saw", "Tr.TlSaw", "tr_tl_saw.effect", "Tr.FromSide", 2, {"Tr.Var.FromLeft", "Tr.Var.FromRight"},
	 NULL, 0, {NULL}, "Tr.Count.TlTeeth", "Tr.Unit.Levels", 3, 9, 5, true, 0.5f, 3, "graphite", 50},
	{"teb_tr_tl_tess", "Tr.TlTess", "tr_tl_tess.effect", "Tr.TessMode", 2, {"Tr.Var.TlTess.Tri", "Tr.Var.TlTess.Chevron"},
	 NULL, 0, {NULL}, "Tr.Count.TlRows", "Tr.Unit.Levels", 3, 10, 6, false, 0.5f, 3, "petrol", 50},
	{"teb_tr_tl_ticker", "Tr.TlTicker", "tr_tl_ticker.effect", "Tr.LaneDir", 2, {"Tr.Var.Horizontal", "Tr.Var.Vertical"},
	 NULL, 0, {NULL}, "Tr.Count.TlLanes", "Tr.Unit.Strips", 2, 8, 4, false, 0.5f, 4, "oxblood", 50},
	{"teb_tr_tl_iso", "Tr.TlIso", "tr_tl_iso.effect", NULL, 0, {NULL}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0,
	 true, 0.72f, 1, "espresso", 50},
	{"teb_tr_tl_halves", "Tr.TlHalves", "tr_tl_halves.effect", "Tr.HalvesMode", 2,
	 {"Tr.Var.TlHalf.Discs", "Tr.Var.TlHalf.Rings"}, NULL, 0, {NULL}, "Tr.Count.TlHalves", "Tr.Unit.FlPcs", 3, 9, 5,
	 true, 0.45f, 3, "cobalt", 50},
	{"teb_tr_tl_mirror", "Tr.TlMirror", "tr_tl_mirror.effect", "Tr.MirrorMode", 2,
	 {"Tr.Var.TlMir.Swap", "Tr.Var.TlMir.Kaleido"}, NULL, 0, {NULL}, "Tr.Count.TlColumns", "Tr.Unit.TlCols", 2, 6, 3,
	 true, 0.44f, 4, "slate", 50},
	{"teb_tr_tl_composer", "Tr.TlComposer", "tr_tl_composer.effect", "Tr.Composition", 2,
	 {"Tr.Var.TlComp.A", "Tr.Var.TlComp.B"}, NULL, 0, {NULL}, NULL, NULL, 0, 0, 0, true, 0.4f, 1, "mustard", 50},
};
#define TR_KIND_COUNT (sizeof(k_kinds) / sizeof(k_kinds[0]))

/* ---------------------------------------------------------- palettes */
/* short_edit_b mg-core.js PAL (ground / ink / accent) */
struct tr_palette {
	const char *id;
	const char *key;
	uint32_t g, i, a; /* 0xRRGGBB */
};

static const struct tr_palette k_palettes[] = {
	{"slate", "Tr.Pal.Slate", 0x1d2126, 0xe9e7e1, 0xff8a1f},
	{"noir", "Tr.Pal.Noir", 0x09090b, 0xf1f1ef, 0xe3182f},
	{"bone", "Tr.Pal.Bone", 0xdedcd5, 0x1d2126, 0xff8a1f},
	{"paper", "Tr.Pal.Paper", 0xf4f4f1, 0x0a0a0a, 0x009dff},
	{"mint", "Tr.Pal.Mint", 0x0e1513, 0xdcece3, 0x2bff9e},
	{"oxblood", "Tr.Pal.Oxblood", 0x2a0b12, 0xf7d6dc, 0xff4d8d},
	{"petrol", "Tr.Pal.Petrol", 0x0c3a43, 0xe6f0ee, 0xffb23e},
	{"sand", "Tr.Pal.Sand", 0xe3d7c1, 0x161412, 0x5b2cff},
	{"cobalt", "Tr.Pal.Cobalt", 0x0a1640, 0xe6ebff, 0xff9d00},
	{"mustard", "Tr.Pal.Mustard", 0xe9b61e, 0x15120a, 0xfdfaf2},
	{"graphite", "Tr.Pal.Graphite", 0x17151d, 0xd8d3ff, 0xff4fd8},
	{"espresso", "Tr.Pal.Espresso", 0x1c140e, 0xf0e2c6, 0xe6a817},
	{"steel", "Tr.Pal.Steel", 0x0d1013, 0xe8ecef, 0x7fd6ff},
};
#define TR_PALETTE_COUNT (sizeof(k_palettes) / sizeof(k_palettes[0]))

/* ------------------------------------------------------------ instance */

/* text mask atlas (KNOCKOUT / COUNT): the word in the top half, the numerals
 * 1..4 in four square cells in the bottom half; coverage in a GS_R8 texture */
#define MASK_W 2048
#define MASK_H 1024
#define MASK_ROW 512
#define MASK_LETTERS 16

struct tr_mask_meta {
	bool word_ok, dig_ok;
	int letters;
	struct vec4 word;                   /* word ink box, atlas uv */
	struct vec4 glyph_x[MASK_LETTERS / 4]; /* right edge of each letter across the ink box */
	struct vec4 dig;                    /* union ink box of the numerals in cell 0, atlas uv */
	struct vec4 ink[2];                 /* stroke point of 1..4 inside the numeral box */
};

struct tr_data {
	obs_source_t *source;
	const struct tr_kind *kind;
	gs_effect_t *effect;
	gs_eparam_t *p_a, *p_b, *p_prog, *p_res, *p_g, *p_i, *p_acc, *p_opt, *p_opt2;
	gs_eparam_t *p_impact, *p_shard_a, *p_shard_b; /* shatter only */
	gs_eparam_t *p_shard_c, *p_glass, *p_imp, *p_web_n, *p_web_l, *p_web_c;
	gs_eparam_t *p_hold, *p_film; /* film: held frame */
	gs_eparam_t *p_mask, *p_mask_info, *p_mask_word, *p_glyph_x, *p_dig_box, *p_dig_ink; /* text mask */
	struct vec4 g, i, a;
	float variant, count_or_style, duo, finish, cut_style, seed;
	bool calibre;

	/* film FREEZE / STEP: a copy of the scene at the hold point */
	gs_texture_t *hold;
	int hold_id;
	bool hold_b, hold_ok;

	/* text mask */
	gs_texture_t *mask;
	char *mask_sig;
	struct tr_mask_meta mask_meta;
};

static float srgb_to_linear(float c)
{
	return c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f);
}

static void color_from_rgb(struct vec4 *out, uint32_t rgb)
{
	vec4_set(out, srgb_to_linear(((rgb >> 16) & 0xff) / 255.0f), srgb_to_linear(((rgb >> 8) & 0xff) / 255.0f),
		 srgb_to_linear((rgb & 0xff) / 255.0f), 1.0f);
}

/* OBS colour settings are 0xAABBGGRR */
static uint32_t obs_color_to_rgb(long long c)
{
	uint32_t v = (uint32_t)c;
	return ((v & 0xff) << 16) | (v & 0xff00) | ((v >> 16) & 0xff);
}

static uint32_t rgb_to_obs_color(uint32_t rgb)
{
	return 0xff000000u | ((rgb & 0xff) << 16) | (rgb & 0xff00) | ((rgb >> 16) & 0xff);
}

static const struct tr_palette *find_palette(const char *id)
{
	for (size_t i = 0; i < TR_PALETTE_COUNT; ++i)
		if (id && strcmp(k_palettes[i].id, id) == 0)
			return &k_palettes[i];
	return NULL;
}

static const char *tr_get_name(void *type_data)
{
	const struct tr_kind *k = type_data;
	return obs_module_text(k->name_key);
}

/* ----------------------------------------------------------- text mask */

static bool kind_uses_text(const struct tr_kind *k)
{
	return strcmp(k->effect, "tr_knockout.effect") == 0 || strcmp(k->effect, "tr_count.effect") == 0;
}

#define MASK_DEFAULT_FACE "Arial Black"

#ifdef _WIN32
static HFONT mask_font(const char *face, int flags, int px)
{
	wchar_t wface[LF_FACESIZE];
	const char *f = (face && face[0]) ? face : MASK_DEFAULT_FACE;
	if (!MultiByteToWideChar(CP_UTF8, 0, f, -1, wface, LF_FACESIZE))
		wcscpy(wface, L"Arial");
	wface[LF_FACESIZE - 1] = 0;

	LOGFONTW lf;
	memset(&lf, 0, sizeof(lf));
	lf.lfHeight = -px;
	lf.lfWeight = (flags & OBS_FONT_BOLD) ? FW_BOLD : FW_NORMAL;
	lf.lfItalic = (flags & OBS_FONT_ITALIC) ? 1 : 0;
	lf.lfQuality = ANTIALIASED_QUALITY;
	lf.lfCharSet = DEFAULT_CHARSET;
	wcsncpy(lf.lfFaceName, wface, LF_FACESIZE - 1);
	return CreateFontIndirectW(&lf);
}

/* ink bounding box of coverage > 24 inside [x0, x1) x [y0, y1); false if empty */
static bool mask_ink_box(const uint8_t *cov, int x0, int y0, int x1, int y1, int box[4])
{
	int bx0 = x1, by0 = y1, bx1 = -1, by1 = -1;
	for (int y = y0; y < y1; ++y) {
		const uint8_t *row = cov + (size_t)y * MASK_W;
		for (int x = x0; x < x1; ++x) {
			if (row[x] > 24) {
				if (x < bx0)
					bx0 = x;
				if (x > bx1)
					bx1 = x;
				if (y < by0)
					by0 = y;
				if (y > by1)
					by1 = y;
			}
		}
	}
	if (bx1 < 0)
		return false;
	box[0] = bx0 - 2 < x0 ? x0 : bx0 - 2;
	box[1] = by0 - 2 < y0 ? y0 : by0 - 2;
	box[2] = bx1 + 3 > x1 ? x1 : bx1 + 3;
	box[3] = by1 + 3 > y1 ? y1 : by1 + 3;
	return true;
}

/* the point deepest inside the strokes of one numeral cell (chamfer distance
 * on 4 px blocks); returns false if no block is solid */
#define INK_B 4
#define INK_G (MASK_ROW / INK_B)
static bool mask_ink_point(const uint8_t *cov, int cx0, int cy0, float *ox, float *oy)
{
	int *dist = bmalloc(sizeof(int) * INK_G * INK_G);
	for (int gy = 0; gy < INK_G; ++gy)
		for (int gx = 0; gx < INK_G; ++gx) {
			int sum = 0;
			for (int y = 0; y < INK_B; ++y)
				for (int x = 0; x < INK_B; ++x)
					sum += cov[(size_t)(cy0 + gy * INK_B + y) * MASK_W + cx0 + gx * INK_B + x];
			dist[gy * INK_G + gx] = sum > 160 * INK_B * INK_B ? 1 << 20 : 0;
		}
#define DAT(x, y) (((x) < 0 || (y) < 0 || (x) >= INK_G || (y) >= INK_G) ? 0 : dist[(y) * INK_G + (x)])
	for (int y = 0; y < INK_G; ++y)
		for (int x = 0; x < INK_G; ++x) {
			int d = dist[y * INK_G + x];
			if (!d)
				continue;
			int c = DAT(x - 1, y) + 3;
			if (DAT(x, y - 1) + 3 < c)
				c = DAT(x, y - 1) + 3;
			if (DAT(x - 1, y - 1) + 4 < c)
				c = DAT(x - 1, y - 1) + 4;
			if (DAT(x + 1, y - 1) + 4 < c)
				c = DAT(x + 1, y - 1) + 4;
			dist[y * INK_G + x] = c < d ? c : d;
		}
	int best = 0, bx = 0, by = 0;
	for (int y = INK_G - 1; y >= 0; --y)
		for (int x = INK_G - 1; x >= 0; --x) {
			int d = dist[y * INK_G + x];
			if (!d)
				continue;
			int c = DAT(x + 1, y) + 3;
			if (DAT(x, y + 1) + 3 < c)
				c = DAT(x, y + 1) + 3;
			if (DAT(x + 1, y + 1) + 4 < c)
				c = DAT(x + 1, y + 1) + 4;
			if (DAT(x - 1, y + 1) + 4 < c)
				c = DAT(x - 1, y + 1) + 4;
			d = c < d ? c : d;
			dist[y * INK_G + x] = d;
			if (d >= best) {
				best = d;
				bx = x;
				by = y;
			}
		}
#undef DAT
	bfree(dist);
	if (best <= 0)
		return false;
	*ox = (float)(cx0 + bx * INK_B) + INK_B * 0.5f;
	*oy = (float)(cy0 + by * INK_B) + INK_B * 0.5f;
	return true;
}

/* render the word and the numerals 1..4 with GDI; returns MASK_W*MASK_H
 * coverage bytes (bfree) and fills the layout metadata */
static uint8_t *mask_raster(const char *text, const char *face, int flags, struct tr_mask_meta *m)
{
	HDC hdc = CreateCompatibleDC(NULL);
	if (!hdc)
		return NULL;
	BITMAPINFO bmi;
	memset(&bmi, 0, sizeof(bmi));
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = MASK_W;
	bmi.bmiHeader.biHeight = -MASK_H; /* top-down */
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;
	void *bits = NULL;
	HBITMAP dib = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
	if (!dib || !bits) {
		if (dib)
			DeleteObject(dib);
		DeleteDC(hdc);
		return NULL;
	}
	HBITMAP oldb = (HBITMAP)SelectObject(hdc, dib);
	memset(bits, 0, (size_t)MASK_W * MASK_H * 4);
	SetBkMode(hdc, TRANSPARENT);
	SetTextColor(hdc, RGB(255, 255, 255));
	SetTextAlign(hdc, TA_LEFT | TA_TOP | TA_NOUPDATECP);

	/* the word, centred in the top half, as large as fits */
	wchar_t *w = NULL;
	int wl = 0;
	if (text && text[0]) {
		int need = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
		if (need > 1) {
			w = bmalloc(sizeof(wchar_t) * (size_t)need);
			wl = MultiByteToWideChar(CP_UTF8, 0, text, -1, w, need) - 1;
			if (wl > 64)
				wl = (w[63] >= 0xD800 && w[63] <= 0xDBFF) ? 63 : 64;
			if (wl < 0)
				wl = 0;
		}
	}
	float edges[MASK_LETTERS];
	int nl = 0, wx0 = 0;
	if (wl > 0) {
		int fpx = 400;
		HFONT font = mask_font(face, flags, fpx);
		HFONT oldf = (HFONT)SelectObject(hdc, font);
		SIZE sz;
		GetTextExtentPoint32W(hdc, w, wl, &sz);
		const int maxw = MASK_W - 96, maxh = MASK_ROW - 24;
		if (sz.cx > maxw || sz.cy > maxh) {
			float sc = fminf((float)maxw / (float)(sz.cx > 0 ? sz.cx : 1), (float)maxh / (float)(sz.cy > 0 ? sz.cy : 1));
			fpx = (int)((float)fpx * sc);
			if (fpx < 16)
				fpx = 16;
			SelectObject(hdc, oldf);
			DeleteObject(font);
			font = mask_font(face, flags, fpx);
			oldf = (HFONT)SelectObject(hdc, font);
			GetTextExtentPoint32W(hdc, w, wl, &sz);
		}
		wx0 = (MASK_W - sz.cx) / 2;
		TextOutW(hdc, wx0, (MASK_ROW - sz.cy) / 2, w, wl);
		for (int i = 0; i < wl; ++i) {
			if (w[i] >= 0xD800 && w[i] <= 0xDBFF && i + 1 < wl)
				++i;
			SIZE e;
			GetTextExtentPoint32W(hdc, w, i + 1, &e);
			if (nl < MASK_LETTERS)
				edges[nl++] = (float)(wx0 + e.cx);
			else
				edges[MASK_LETTERS - 1] = (float)(wx0 + e.cx);
		}
		SelectObject(hdc, oldf);
		DeleteObject(font);
	}
	bfree(w);

	/* the numerals, each centred in its own cell */
	{
		int fpx = 420;
		HFONT font = mask_font(face, flags, fpx);
		HFONT oldf = (HFONT)SelectObject(hdc, font);
		LONG mx = 1, my = 1;
		for (int d = 0; d < 4; ++d) {
			wchar_t ch = (wchar_t)(L'1' + d);
			SIZE sz;
			GetTextExtentPoint32W(hdc, &ch, 1, &sz);
			mx = sz.cx > mx ? sz.cx : mx;
			my = sz.cy > my ? sz.cy : my;
		}
		const LONG room = MASK_ROW - 16;
		if (mx > room || my > room) {
			fpx = (int)((float)fpx * fminf((float)room / (float)mx, (float)room / (float)my));
			SelectObject(hdc, oldf);
			DeleteObject(font);
			font = mask_font(face, flags, fpx < 16 ? 16 : fpx);
			oldf = (HFONT)SelectObject(hdc, font);
		}
		for (int d = 0; d < 4; ++d) {
			wchar_t ch = (wchar_t)(L'1' + d);
			SIZE sz;
			GetTextExtentPoint32W(hdc, &ch, 1, &sz);
			TextOutW(hdc, d * MASK_ROW + (MASK_ROW - sz.cx) / 2, MASK_ROW + (MASK_ROW - sz.cy) / 2, &ch, 1);
		}
		SelectObject(hdc, oldf);
		DeleteObject(font);
	}
	GdiFlush();

	uint8_t *cov = bmalloc((size_t)MASK_W * MASK_H);
	const uint8_t *src = bits;
	for (size_t i = 0; i < (size_t)MASK_W * MASK_H; ++i) {
		uint8_t b = src[i * 4 + 0], g = src[i * 4 + 1], r = src[i * 4 + 2];
		cov[i] = b > g ? (b > r ? b : r) : (g > r ? g : r);
	}
	SelectObject(hdc, oldb);
	DeleteObject(dib);
	DeleteDC(hdc);

	/* layout metadata */
	int box[4];
	m->word_ok = nl > 0 && mask_ink_box(cov, 0, 0, MASK_W, MASK_ROW, box);
	if (m->word_ok) {
		vec4_set(&m->word, (float)box[0] / MASK_W, (float)box[1] / MASK_H, (float)box[2] / MASK_W,
			 (float)box[3] / MASK_H);
		float e[MASK_LETTERS];
		for (int i = 0; i < MASK_LETTERS; ++i)
			e[i] = i < nl ? (edges[i] - (float)box[0]) / (float)(box[2] - box[0]) : 2.0f;
		for (int i = 0; i < MASK_LETTERS / 4; ++i)
			vec4_set(&m->glyph_x[i], e[i * 4], e[i * 4 + 1], e[i * 4 + 2], e[i * 4 + 3]);
		m->letters = nl;
	}
	int ub[4] = {MASK_ROW, MASK_ROW, -1, -1};
	bool any = false;
	for (int d = 0; d < 4; ++d) {
		if (!mask_ink_box(cov, d * MASK_ROW, MASK_ROW, (d + 1) * MASK_ROW, MASK_H, box))
			continue;
		any = true;
		box[0] -= d * MASK_ROW;
		box[2] -= d * MASK_ROW;
		box[1] -= MASK_ROW;
		box[3] -= MASK_ROW;
		if (box[0] < ub[0])
			ub[0] = box[0];
		if (box[1] < ub[1])
			ub[1] = box[1];
		if (box[2] > ub[2])
			ub[2] = box[2];
		if (box[3] > ub[3])
			ub[3] = box[3];
	}
	m->dig_ok = any && ub[2] > ub[0] && ub[3] > ub[1];
	if (m->dig_ok) {
		vec4_set(&m->dig, (float)ub[0] / MASK_W, (float)(MASK_ROW + ub[1]) / MASK_H, (float)ub[2] / MASK_W,
			 (float)(MASK_ROW + ub[3]) / MASK_H);
		float ink[8];
		for (int d = 0; d < 4; ++d) {
			float x, y;
			if (mask_ink_point(cov, d * MASK_ROW, MASK_ROW, &x, &y)) {
				ink[d * 2] = (x - (float)(d * MASK_ROW + ub[0])) / (float)(ub[2] - ub[0]);
				ink[d * 2 + 1] = (y - (float)(MASK_ROW + ub[1])) / (float)(ub[3] - ub[1]);
			} else {
				ink[d * 2] = 0.5f;
				ink[d * 2 + 1] = 0.5f;
			}
		}
		vec4_set(&m->ink[0], ink[0], ink[1], ink[2], ink[3]);
		vec4_set(&m->ink[1], ink[4], ink[5], ink[6], ink[7]);
	}
	return cov;
}
#endif /* _WIN32 */

/* re-render the mask when the text or the font changed (no-op otherwise) */
static void mask_update(struct tr_data *tr, obs_data_t *s)
{
	const char *text = obs_data_get_string(s, "text");
	const char *face = MASK_DEFAULT_FACE;
	int flags = 0;
	obs_data_t *font = obs_data_get_obj(s, "font");
	if (font) {
		const char *f = obs_data_get_string(font, "face");
		if (f && f[0])
			face = f;
		flags = (int)obs_data_get_int(font, "flags");
	}
	struct dstr sig = {0};
	dstr_printf(&sig, "%s\n%s\n%d", text ? text : "", face, flags);
	const bool same = tr->mask_sig && strcmp(tr->mask_sig, sig.array) == 0;
	if (!same) {
		struct tr_mask_meta m;
		memset(&m, 0, sizeof(m));
		uint8_t *cov = NULL;
#ifdef _WIN32
		cov = mask_raster(text, face, flags, &m);
#endif
		obs_enter_graphics();
		if (tr->mask)
			gs_texture_destroy(tr->mask);
		tr->mask = NULL;
		if (cov) {
			const uint8_t *planes[1] = {cov};
			tr->mask = gs_texture_create(MASK_W, MASK_H, GS_R8, 1, planes, 0);
		}
		if (!tr->mask)
			m.word_ok = m.dig_ok = false;
		tr->mask_meta = m;
		obs_leave_graphics();
		bfree(cov);
		bfree(tr->mask_sig);
		tr->mask_sig = bstrdup(sig.array);
	}
	dstr_free(&sig);
	if (font)
		obs_data_release(font);
}

static void mask_upload(struct tr_data *tr)
{
	const struct tr_mask_meta *m = &tr->mask_meta;
	struct vec4 info;
	vec4_set(&info, m->word_ok ? 1.0f : 0.0f, (float)m->letters, m->dig_ok ? 1.0f : 0.0f, 0.0f);
	gs_effect_set_texture(tr->p_mask, tr->mask);
	if (tr->p_mask_info)
		gs_effect_set_vec4(tr->p_mask_info, &info);
	if (tr->p_mask_word)
		gs_effect_set_vec4(tr->p_mask_word, &m->word);
	if (tr->p_glyph_x)
		gs_effect_set_val(tr->p_glyph_x, m->glyph_x, sizeof(m->glyph_x));
	if (tr->p_dig_box)
		gs_effect_set_vec4(tr->p_dig_box, &m->dig);
	if (tr->p_dig_ink)
		gs_effect_set_val(tr->p_dig_ink, m->ink, sizeof(m->ink));
}

static void tr_update(void *data, obs_data_t *s)
{
	struct tr_data *tr = data;
	const struct tr_kind *k = tr->kind;
	if (tr->p_mask)
		mask_update(tr, s);
	tr->variant = (float)obs_data_get_int(s, "variant");
	if (k->count_label)
		tr->count_or_style = (float)obs_data_get_int(s, "count");
	else
		tr->count_or_style = (float)obs_data_get_int(s, "style");
	tr->duo = obs_data_get_bool(s, "duotone") ? 1.0f : 0.0f;
	tr->finish = (float)obs_data_get_int(s, "finish") / 100.0f;
	tr->cut_style = (float)obs_data_get_int(s, "cut");

	const struct tr_palette *pal = find_palette(obs_data_get_string(s, "palette"));
	if (pal) {
		color_from_rgb(&tr->g, pal->g);
		color_from_rgb(&tr->i, pal->i);
		color_from_rgb(&tr->a, pal->a);
	} else {
		color_from_rgb(&tr->g, obs_color_to_rgb(obs_data_get_int(s, "col_g")));
		color_from_rgb(&tr->i, obs_color_to_rgb(obs_data_get_int(s, "col_i")));
		color_from_rgb(&tr->a, obs_color_to_rgb(obs_data_get_int(s, "col_a")));
	}
}

static void *tr_create(obs_data_t *settings, obs_source_t *source)
{
	const struct tr_kind *k = obs_source_get_type_data(source);
	if (!k)
		return NULL;

	char rel[128];
	snprintf(rel, sizeof(rel), "effects/%s", k->effect);
	char *file = obs_module_file(rel);
	obs_enter_graphics();
	gs_effect_t *effect = file ? gs_effect_create_from_file(file, NULL) : NULL;
	obs_leave_graphics();
	bfree(file);
	if (!effect) {
		blog(LOG_ERROR, "[total-effect-bundle] could not load transition shader %s", k->effect);
		return NULL;
	}

	struct tr_data *tr = bzalloc(sizeof(*tr));
	tr->source = source;
	tr->kind = k;
	tr->effect = effect;
	tr->p_a = gs_effect_get_param_by_name(effect, "tex_a");
	tr->p_b = gs_effect_get_param_by_name(effect, "tex_b");
	tr->p_prog = gs_effect_get_param_by_name(effect, "prog");
	tr->p_res = gs_effect_get_param_by_name(effect, "res");
	tr->p_g = gs_effect_get_param_by_name(effect, "col_g");
	tr->p_i = gs_effect_get_param_by_name(effect, "col_i");
	tr->p_acc = gs_effect_get_param_by_name(effect, "col_a");
	tr->p_opt = gs_effect_get_param_by_name(effect, "opt");
	tr->p_opt2 = gs_effect_get_param_by_name(effect, "opt2");
	tr->p_impact = gs_effect_get_param_by_name(effect, "impact_px");
	tr->p_shard_a = gs_effect_get_param_by_name(effect, "shard_a");
	tr->p_shard_b = gs_effect_get_param_by_name(effect, "shard_b");
	tr->p_shard_c = gs_effect_get_param_by_name(effect, "shard_c");
	tr->p_glass = gs_effect_get_param_by_name(effect, "glass");
	tr->p_imp = gs_effect_get_param_by_name(effect, "imp_a");
	tr->p_web_n = gs_effect_get_param_by_name(effect, "web_n");
	tr->p_web_l = gs_effect_get_param_by_name(effect, "web_l");
	tr->p_web_c = gs_effect_get_param_by_name(effect, "web_c");
	tr->p_hold = gs_effect_get_param_by_name(effect, "tex_hold");
	tr->p_film = gs_effect_get_param_by_name(effect, "film_info");
	tr->p_mask = gs_effect_get_param_by_name(effect, "tex_mask");
	tr->p_mask_info = gs_effect_get_param_by_name(effect, "mask_info");
	tr->p_mask_word = gs_effect_get_param_by_name(effect, "mask_word");
	tr->p_glyph_x = gs_effect_get_param_by_name(effect, "glyph_x");
	tr->p_dig_box = gs_effect_get_param_by_name(effect, "dig_box");
	tr->p_dig_ink = gs_effect_get_param_by_name(effect, "dig_ink");
	tr->calibre = strcmp(k->id, "teb_tr_calibre") == 0;
	tr->hold_id = -1;
	tr_update(tr, settings);
	return tr;
}

static void tr_destroy(void *data)
{
	struct tr_data *tr = data;
	obs_enter_graphics();
	gs_effect_destroy(tr->effect);
	if (tr->hold)
		gs_texture_destroy(tr->hold);
	if (tr->mask)
		gs_texture_destroy(tr->mask);
	obs_leave_graphics();
	bfree(tr->mask_sig);
	bfree(tr);
}

/* a new random layout (impact point, cut accent position...) every time */
static void tr_start(void *data)
{
	struct tr_data *tr = data;
	tr->seed = fmodf(tr->seed + 1.0f + (float)(os_gettime_ns() % 997) * 0.001f, 1000.0f);
	tr->hold_id = -1;
}

/* ------------------------------------------------------------- shatter */

#define SHATTER_N 14

/* deterministic random 0..1 for (seed, k, salt) */
static float rnd3(float seed, int k, int salt)
{
	uint32_t h = (uint32_t)(seed * 1000.0f) * 2654435761u ^ (uint32_t)(k * 97 + salt * 7919) * 2246822519u;
	h ^= h >> 15;
	h *= 2246822519u;
	h ^= h >> 13;
	h *= 3266489917u;
	h ^= h >> 16;
	return (float)(h & 0xffffff) / (float)0x1000000;
}

#define TR_PI_F 3.14159265f

static float clamp01f(float x)
{
	return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x);
}

/* mg-core snap(): 1 - 2^(-10p) cos(p pi wob) */
static float snap_e(float p, float wob)
{
	if (p <= 0.0f)
		return 0.0f;
	if (p >= 1.0f)
		return 1.0f;
	return 1.0f - exp2f(-10.0f * p) * cosf(p * TR_PI_F * wob);
}

static float smooth01(float x)
{
	x = clamp01f(x);
	return x * x * (3.0f - 2.0f * x);
}

/* how the pane moves once it breaks */
enum glass_motion { GL_FALL, GL_BLAST, GL_WIND, GL_REWIND, GL_IMPLODE, GL_CHUNKS };

/* impacts, their times and the break, per kind / variant / style */
struct glass_plan {
	int n;
	struct vec2 im[2];
	float t_imp[2];
	float t_break;
	float seed_r; /* seed spread around the impacts (1080-line px) */
	int motion;
};

static void glass_plan_for(const struct tr_data *tr, float W, float H, struct glass_plan *g)
{
	memset(g, 0, sizeof(*g));
	g->n = 1;
	if (!tr->calibre) {
		/* stress fracture: one impact, the pane goes at 0.3 */
		if (tr->variant < 0.5f)
			vec2_set(&g->im[0], W * 0.5f, H * 0.46f);
		else if (tr->variant < 1.5f)
			vec2_set(&g->im[0], W * (0.25f + rnd3(tr->seed, 1, 61) * 0.5f),
				 H * (0.25f + rnd3(tr->seed, 2, 62) * 0.5f));
		else
			vec2_set(&g->im[0], W * 0.3f, H * 0.32f);
		g->t_break = 0.3f;
		g->seed_r = 620.0f;
		const int st = (int)(tr->count_or_style + 0.5f);
		g->motion = st == 1 ? GL_BLAST : st == 2 ? GL_WIND : st == 3 ? GL_REWIND : GL_FALL;
		return;
	}
	/* large calibre (hc-one / hc-double / hc-shock / hc-through) */
	g->seed_r = 900.0f;
	g->t_imp[0] = 0.03f;
	switch ((int)(tr->variant + 0.5f)) {
	case 1:
		g->n = 2;
		vec2_set(&g->im[0], W * 0.32f, H * (0.32f + rnd3(tr->seed, 1, 63) * 0.1f));
		vec2_set(&g->im[1], W * 0.7f, H * (0.48f + rnd3(tr->seed, 2, 64) * 0.1f));
		g->t_imp[1] = 0.2f;
		g->t_break = 0.44f;
		g->motion = GL_FALL;
		break;
	case 2:
		vec2_set(&g->im[0], W * 0.5f, H * 0.46f);
		g->t_break = 0.3f;
		g->motion = GL_BLAST;
		break;
	case 3:
		vec2_set(&g->im[0], W * (0.4f + rnd3(tr->seed, 4, 65) * 0.2f), H * 0.38f);
		g->t_break = 0.36f;
		g->motion = GL_CHUNKS;
		break;
	default:
		vec2_set(&g->im[0], W * 0.5f, H * 0.42f);
		g->t_break = 0.36f;
		g->motion = GL_IMPLODE;
		break;
	}
}

/* large calibre: the spider-web of each heavy impact (16 jagged spokes of 7
 * segments + up to 6 rings of chords between neighbouring spokes), grown to
 * this frame's extent; hidden chords are parked far outside the frame */
#define WEB_SPOKES 16
#define WEB_RINGS 6
static void calibre_web(struct tr_data *tr, const struct glass_plan *g, float t, float u)
{
	struct vec4 wn[2 * WEB_SPOKES * 4], wl[2 * WEB_SPOKES], wc[2 * WEB_SPOKES * WEB_RINGS];
	const float reach = 820.0f * u;
	for (int i = 0; i < 2 * WEB_SPOKES * WEB_RINGS; ++i)
		vec4_set(&wc[i], -1e5f, -1e5f, -1e5f, -1e5f);
	for (int i = 0; i < 2; ++i) {
		const float age = t - g->t_imp[i];
		const float grow = (i >= g->n || age < 0.0f) ? 0.0f : snap_e(clamp01f(age / 0.25f), 1.1f);
		float len[WEB_SPOKES];
		struct vec2 nodes[WEB_SPOKES][8];
		for (int j = 0; j < WEB_SPOKES; ++j) {
			const int key = i * 400 + j;
			float a = (float)j / WEB_SPOKES * 2.0f * TR_PI_F + (rnd3(tr->seed, key, 101) - 0.5f) * 0.3f;
			len[j] = reach * (0.45f + rnd3(tr->seed, key, 102) * 0.75f);
			nodes[j][0] = g->im[i];
			for (int s = 1; s < 8; ++s) {
				a += (rnd3(tr->seed, key * 9 + s, 103) - 0.5f) * 0.2f;
				const float r = len[j] * (float)s / 7.0f;
				vec2_set(&nodes[j][s], g->im[i].x + cosf(a) * r, g->im[i].y + sinf(a) * r);
			}
			const float vis = grow <= 0.0f ? 0.0f
							: ceilf(7.0f * clamp01f(grow * (1.2f - len[j] / (2000.0f * u))));
			vec4_set(&wl[i * WEB_SPOKES + j], len[j], vis, 0.0f, 0.0f);
			for (int m = 0; m < 4; ++m)
				vec4_set(&wn[i * WEB_SPOKES * 4 + j * 4 + m], nodes[j][2 * m].x, nodes[j][2 * m].y,
					 nodes[j][2 * m + 1].x, nodes[j][2 * m + 1].y);
		}
		if (grow <= 0.0f)
			continue;
		for (int k = 0; k < WEB_SPOKES; ++k) {
			const int kb = (k + 1) % WEB_SPOKES;
			for (int q = 1; q <= WEB_RINGS; ++q) {
				const float f = (float)q / (WEB_RINGS + 1);
				if (grow <= f * 1.1f || rnd3(tr->seed, i * 300 + k * 7 + q, 105) < 0.25f)
					continue;
				int ia = (int)lroundf(f * 7.0f * (reach / len[k]) * 0.9f);
				int ib = (int)lroundf(f * 7.0f * (reach / len[kb]) * 0.9f);
				ia = ia > 7 ? 7 : ia;
				ib = ib > 7 ? 7 : ib;
				if (ia < 1 || ib < 1)
					continue;
				vec4_set(&wc[i * WEB_SPOKES * WEB_RINGS + k * WEB_RINGS + (q - 1)], nodes[k][ia].x,
					 nodes[k][ia].y, nodes[kb][ib].x, nodes[kb][ib].y);
			}
		}
	}
	if (tr->p_web_n)
		gs_effect_set_val(tr->p_web_n, wn, sizeof(wn));
	if (tr->p_web_l)
		gs_effect_set_val(tr->p_web_l, wl, sizeof(wl));
	if (tr->p_web_c)
		gs_effect_set_val(tr->p_web_c, wc, sizeof(wc));
}

/* seeds (dense around the impact) and each shard's motion at progress t;
 * same model as short_edit_b's glass layouts: a short delay by distance from
 * the impact, then the pattern's motion (fall: a push and gravity; blast: a
 * hard push; wind: blown off to the right; rewind: out, flip over, back as
 * the next scene; implode: pulled into the impact; chunks: heavy pieces
 * dropping all at once) */
static void shatter_prepare(struct tr_data *tr, float t, float W, float H, const struct glass_plan *g)
{
	const float u = H / 1080.0f;
	const float diag = sqrtf(W * W + H * H);
	const struct vec2 im = g->im[0];
	const float tb = g->t_break;
	const int mo = g->motion;

	struct vec4 a[SHATTER_N], b[SHATTER_N], c[SHATTER_N];
	for (int k = 0; k < SHATTER_N; ++k) {
		float sx, sy;
		if (rnd3(tr->seed, k, 70) < 0.72f) {
			const struct vec2 *o = &g->im[k % g->n];
			const float ang = rnd3(tr->seed, k, 71) * 6.2831853f;
			const float r = powf(rnd3(tr->seed, k, 72), 1.7f) * g->seed_r * u;
			sx = o->x + cosf(ang) * r;
			sy = o->y + sinf(ang) * r;
		} else {
			sx = rnd3(tr->seed, k, 73) * W;
			sy = rnd3(tr->seed, k, 74) * H;
		}
		const float dx = sx - im.x + 0.001f, dy = sy - im.y + 0.001f;
		const float dl = sqrtf(dx * dx + dy * dy);
		float delay = dl / diag;
		delay = mo == GL_CHUNKS ? 0.0f : (delay > 1.0f ? 1.0f : delay) * 0.22f;
		const float q = clamp01f((t - tb - delay) / (1.0f - tb - 0.22f));
		const float r1 = rnd3(tr->seed, k, 83) - 0.5f, r2 = rnd3(tr->seed, k, 84) - 0.5f;
		const float kick = 0.5f + rnd3(tr->seed, k, 81);
		float ox, oy, rot, scx = 1.0f, scy = 1.0f, shade = q, alpha = 1.0f - clamp01f((q - 0.9f) / 0.1f);
		float face = 0.0f, edge = 0.55f;
		switch (mo) {
		case GL_WIND:
			ox = q * q * W * (1.5f + r1 * 0.6f) + r1 * 0.06f * W * q;
			oy = q * q * H * 0.45f + r2 * 0.15f * H * q;
			rot = r2 * 4.0f * q;
			scx = fabsf(cosf(r1 * 6.0f * q));
			break;
		case GL_REWIND: {
			/* out like a blast, then the motion runs backwards; each shard
			 * flips over (edge-on at the turn) and comes back as scene B */
			float m;
			if (q < 0.45f) {
				const float p = 1.0f - q / 0.45f;
				m = 1.0f - p * p * p;
			} else {
				m = 1.0f - smooth01((q - 0.45f) / 0.55f);
			}
			const float push = m * 0.22f * W * kick;
			ox = dx / dl * push + r1 * 0.06f * W * m;
			oy = dy / dl * push + m * m * H * 0.1f;
			rot = r2 * 3.2f * m;
			const float f = smooth01((q - 0.3f) / 0.3f);
			scx = fabsf(cosf(TR_PI_F * f));
			face = f > 0.5f ? 1.0f : 0.0f;
			shade = m;
			alpha = 1.0f;
			edge = 0.55f * clamp01f(m * 3.0f);
			break;
		}
		case GL_IMPLODE: {
			const float p = clamp01f(q / 0.8f);
			const float kq = p * p * p;
			ox = -dx * 0.35f * kq;
			oy = -dy * 0.35f * kq;
			scx = scy = 1.0f - 0.75f * kq;
			rot = r2 * 2.0f * kq;
			alpha = 1.0f - kq;
			shade = kq;
			break;
		}
		case GL_CHUNKS:
			ox = dx / dl * 0.03f * W * q + r1 * 0.06f * W * q;
			oy = dy / dl * 0.03f * W * q + q * q * H * 1.3f;
			rot = r2 * 1.2f * q;
			scx = fabsf(cosf(r1 * 4.0f * q));
			break;
		default: {
			/* fall / blast (the original stress-fracture motion) */
			const bool blast = mo == GL_BLAST;
			const float push = q * (blast ? 0.9f : 0.25f) * W * kick;
			ox = dx / dl * push;
			oy = q * q * H * 1.5f + dy / dl * push;
			rot = (rnd3(tr->seed, k, 82) - 0.5f) * (blast ? 3.2f : 1.6f) * q;
			break;
		}
		}
		vec4_set(&a[k], sx, sy, ox, oy);
		vec4_set(&b[k], cosf(-rot), sinf(-rot), shade, alpha);
		vec4_set(&c[k], scx, scy, face, edge);
	}
	gs_effect_set_vec2(tr->p_impact, &im);
	gs_effect_set_val(tr->p_shard_a, a, sizeof(a));
	gs_effect_set_val(tr->p_shard_b, b, sizeof(b));
	if (tr->p_shard_c)
		gs_effect_set_val(tr->p_shard_c, c, sizeof(c));

	struct vec4 gl, imp[2];
	vec4_set(&gl, tr->calibre ? 1.0f : 0.0f, (float)g->n, tb, (float)mo);
	for (int i = 0; i < 2; ++i)
		vec4_set(&imp[i], g->im[i].x, g->im[i].y, i < g->n ? g->t_imp[i] : 2.0f, 0.0f);
	if (tr->p_glass)
		gs_effect_set_vec4(tr->p_glass, &gl);
	if (tr->p_imp)
		gs_effect_set_val(tr->p_imp, imp, sizeof(imp));
	if (tr->calibre)
		calibre_web(tr, g, t, u);
}

/* ---------------------------------------------------------------- film */

/* transports (opt.y) and their timing; keep in step with tr_film.effect */
enum film_mode { FILM_ROLL, FILM_FREEZE, FILM_FF, FILM_STEP };
#define FILM_FREEZE_AT 0.14f
#define FILM_SLIP_B 0.78f
#define FILM_STEP_A 0.06f
#define FILM_STEP_B 0.86f
#define FILM_STEP_LEN 0.08f
#define FILM_STEP_CUT 5 /* steps from here on hold scene B (0.06 + 5 * 0.08 = 0.46) */

static float film_cut_at(int mode)
{
	switch (mode) {
	case FILM_FREEZE:
		return 0.70f; /* the frame line passes mid-slip */
	case FILM_STEP:
		return FILM_STEP_A + FILM_STEP_CUT * FILM_STEP_LEN;
	default:
		return 0.5f;
	}
}

/* FREEZE / STEP: copy the scene into the hold texture at each hold point */
static void film_hold(struct tr_data *tr, gs_texture_t *a, gs_texture_t *b, float t)
{
	const int mode = (int)(tr->count_or_style + 0.5f);
	int id = -1;
	bool use_b = false;
	if (mode == FILM_FREEZE && t >= FILM_FREEZE_AT && t < FILM_SLIP_B) {
		id = 0;
	} else if (mode == FILM_STEP && t >= FILM_STEP_A && t < FILM_STEP_B) {
		id = (int)floorf((t - FILM_STEP_A) / FILM_STEP_LEN);
		use_b = id >= FILM_STEP_CUT;
	}
	if (id < 0) {
		tr->hold_id = -1;
		tr->hold_ok = false;
	} else if (id != tr->hold_id || use_b != tr->hold_b) {
		gs_texture_t *src = use_b ? b : a;
		const uint32_t w = gs_texture_get_width(src), h = gs_texture_get_height(src);
		const enum gs_color_format f = gs_texture_get_color_format(src);
		if (tr->hold && (gs_texture_get_width(tr->hold) != w || gs_texture_get_height(tr->hold) != h ||
				 gs_texture_get_color_format(tr->hold) != f)) {
			gs_texture_destroy(tr->hold);
			tr->hold = NULL;
		}
		if (!tr->hold && w && h)
			tr->hold = gs_texture_create(w, h, f, 1, NULL, 0);
		tr->hold_ok = tr->hold != NULL;
		if (tr->hold_ok)
			gs_copy_texture(tr->hold, src);
		tr->hold_id = id;
		tr->hold_b = use_b;
	}
	struct vec4 info;
	vec4_set(&info, tr->hold_ok ? 1.0f : 0.0f, use_b ? 1.0f : 0.0f, FILM_STEP_LEN, use_b ? 1.0f : 0.0f);
	if (tr->p_film)
		gs_effect_set_vec4(tr->p_film, &info);
	if (tr->hold_ok)
		gs_effect_set_texture_srgb(tr->p_hold, tr->hold);
	else
		gs_effect_set_texture(tr->p_hold, NULL);
}

static void tr_callback(void *data, gs_texture_t *a, gs_texture_t *b, float t, uint32_t cx, uint32_t cy)
{
	struct tr_data *tr = data;
	if (!a && !b)
		return;
	if (!a)
		a = b;
	if (!b)
		b = a;

	const bool previous = gs_framebuffer_srgb_enabled();
	gs_enable_framebuffer_srgb(true);

	const bool glass = tr->p_shard_a && tr->p_shard_b && tr->p_impact;
	struct glass_plan plan;
	if (glass)
		glass_plan_for(tr, (float)cx, (float)cy, &plan);

	float cut = tr->kind->cut_at;
	if (cut < 0.0f) /* droste: the last level is the cut */
		cut = tr->count_or_style / (tr->count_or_style + 1.0f);
	if (glass)
		cut = plan.t_break;
	if (tr->p_hold)
		cut = film_cut_at((int)(tr->count_or_style + 0.5f));

	struct vec2 res;
	vec2_set(&res, (float)cx, (float)cy);
	struct vec4 opt, opt2;
	vec4_set(&opt, tr->variant, tr->count_or_style, tr->duo, tr->finish);
	vec4_set(&opt2, tr->cut_style, tr->seed, cut, 0.0f);

	gs_effect_set_texture_srgb(tr->p_a, a);
	gs_effect_set_texture_srgb(tr->p_b, b);
	gs_effect_set_float(tr->p_prog, t);
	gs_effect_set_vec2(tr->p_res, &res);
	gs_effect_set_vec4(tr->p_g, &tr->g);
	gs_effect_set_vec4(tr->p_i, &tr->i);
	gs_effect_set_vec4(tr->p_acc, &tr->a);
	gs_effect_set_vec4(tr->p_opt, &opt);
	gs_effect_set_vec4(tr->p_opt2, &opt2);
	if (glass)
		shatter_prepare(tr, t, (float)cx, (float)cy, &plan);
	if (tr->p_hold)
		film_hold(tr, a, b, t);
	if (tr->p_mask)
		mask_upload(tr);

	while (gs_effect_loop(tr->effect, "Draw"))
		gs_draw_sprite(NULL, 0, cx, cy);

	gs_enable_framebuffer_srgb(previous);
}

static void tr_video_render(void *data, gs_effect_t *effect)
{
	UNUSED_PARAMETER(effect);
	struct tr_data *tr = data;
	const bool previous = gs_set_linear_srgb(true);
	obs_transition_video_render2(tr->source, tr_callback, NULL);
	gs_set_linear_srgb(previous);
}

static float mix_a(void *data, float t)
{
	UNUSED_PARAMETER(data);
	return 1.0f - t;
}

static float mix_b(void *data, float t)
{
	UNUSED_PARAMETER(data);
	return t;
}

static bool tr_audio_render(void *data, uint64_t *ts_out, struct obs_source_audio_mix *audio, uint32_t mixers,
			    size_t channels, size_t sample_rate)
{
	struct tr_data *tr = data;
	return obs_transition_audio_render(tr->source, ts_out, audio, mixers, channels, sample_rate, mix_a, mix_b);
}

static enum gs_color_space tr_get_color_space(void *data, size_t count, const enum gs_color_space *preferred)
{
	struct tr_data *tr = data;
	const enum gs_color_space ts = obs_transition_video_get_color_space(tr->source);
	enum gs_color_space space = ts;
	for (size_t i = 0; i < count; ++i) {
		space = preferred[i];
		if (space == ts)
			break;
	}
	return space;
}

/* ---------------------------------------------------------- properties */

static bool palette_changed(obs_properties_t *props, obs_property_t *p, obs_data_t *s)
{
	UNUSED_PARAMETER(p);
	const bool custom = find_palette(obs_data_get_string(s, "palette")) == NULL;
	obs_property_set_visible(obs_properties_get(props, "col_g"), custom);
	obs_property_set_visible(obs_properties_get(props, "col_i"), custom);
	obs_property_set_visible(obs_properties_get(props, "col_a"), custom);
	return true;
}

static void tip(obs_property_t *p, const char *key)
{
	if (p)
		obs_property_set_long_description(p, obs_module_text(key));
}

static obs_properties_t *tr_properties(void *data, void *type_data)
{
	UNUSED_PARAMETER(data);
	const struct tr_kind *k = type_data;
	obs_properties_t *props = obs_properties_create();
	obs_property_t *p;

	/* how it moves */
	if (k->n_variants > 0) {
		p = obs_properties_add_list(props, "variant", obs_module_text(k->variant_label), OBS_COMBO_TYPE_LIST,
					    OBS_COMBO_FORMAT_INT);
		for (int i = 0; i < k->n_variants; ++i)
			obs_property_list_add_int(p, obs_module_text(k->variants[i]), i);
	}
	if (k->n_styles > 0) {
		p = obs_properties_add_list(props, "style", obs_module_text(k->style_label), OBS_COMBO_TYPE_LIST,
					    OBS_COMBO_FORMAT_INT);
		for (int i = 0; i < k->n_styles; ++i)
			obs_property_list_add_int(p, obs_module_text(k->styles[i]), i);
	}
	if (k->count_label) {
		p = obs_properties_add_int_slider(props, "count", obs_module_text(k->count_label), k->count_min,
						  k->count_max, 1);
		obs_property_int_set_suffix(p, obs_module_text(k->count_suffix));
	}
	if (kind_uses_text(k)) {
		p = obs_properties_add_text(props, "text", obs_module_text("Tr.Text"), OBS_TEXT_DEFAULT);
		tip(p, "Tr.Text.Tip");
		p = obs_properties_add_font(props, "font", obs_module_text("Tr.Font"));
		tip(p, "Tr.Font.Tip");
	}

	/* colours */
	p = obs_properties_add_list(props, "palette", obs_module_text("Tr.Palette"), OBS_COMBO_TYPE_LIST,
				    OBS_COMBO_FORMAT_STRING);
	for (size_t i = 0; i < TR_PALETTE_COUNT; ++i)
		obs_property_list_add_string(p, obs_module_text(k_palettes[i].key), k_palettes[i].id);
	obs_property_list_add_string(p, obs_module_text("Tr.Pal.Custom"), "custom");
	tip(p, "Tr.Palette.Tip");
	obs_property_set_modified_callback(p, palette_changed);
	obs_properties_add_color(props, "col_g", obs_module_text("Tr.ColG"));
	obs_properties_add_color(props, "col_i", obs_module_text("Tr.ColI"));
	obs_properties_add_color(props, "col_a", obs_module_text("Tr.ColA"));

	p = obs_properties_add_bool(props, "duotone", obs_module_text("Tr.Duotone"));
	tip(p, "Tr.Duotone.Tip");

	p = obs_properties_add_list(props, "cut", obs_module_text("Tr.Cut"), OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(p, obs_module_text("Tr.Cut.None"), 0);
	obs_property_list_add_int(p, obs_module_text("Tr.Cut.Ticks"), 1);
	obs_property_list_add_int(p, obs_module_text("Tr.Cut.Invert"), 2);
	obs_property_list_add_int(p, obs_module_text("Tr.Cut.Dust"), 3);
	obs_property_list_add_int(p, obs_module_text("Tr.Cut.Bar"), 4);
	tip(p, "Tr.Cut.Tip");

	p = obs_properties_add_int_slider(props, "finish", obs_module_text("Tr.Finish"), 0, 100, 5);
	obs_property_int_set_suffix(p, " %");
	tip(p, "Tr.Finish.Tip");

	return props;
}

static void tr_defaults(void *type_data, obs_data_t *s)
{
	const struct tr_kind *k = type_data;
	obs_data_set_default_int(s, "variant", 0);
	obs_data_set_default_int(s, "style", 0);
	if (k->count_label)
		obs_data_set_default_int(s, "count", k->count_def);
	obs_data_set_default_string(s, "palette", k->palette_def);
	const struct tr_palette *pal = find_palette(k->palette_def);
	if (pal) {
		obs_data_set_default_int(s, "col_g", rgb_to_obs_color(pal->g));
		obs_data_set_default_int(s, "col_i", rgb_to_obs_color(pal->i));
		obs_data_set_default_int(s, "col_a", rgb_to_obs_color(pal->a));
	}
	obs_data_set_default_bool(s, "duotone", k->duo_def);
	obs_data_set_default_int(s, "cut", k->cut_def);
	obs_data_set_default_int(s, "finish", k->finish_def);
	if (kind_uses_text(k)) {
		obs_data_set_default_string(s, "text", "NEXT");
		/* No default font object: a default obs_data object here corrupted the
		 * heap when OBS duplicated a new transition for its properties preview.
		 * Without a chosen font the mask uses MASK_DEFAULT_FACE. */
	}
}

/* -------------------------------------------------------- registration */

static struct obs_source_info k_infos[TR_KIND_COUNT];

void teb_transition_register(void)
{
	for (size_t i = 0; i < TR_KIND_COUNT; ++i) {
		struct obs_source_info *info = &k_infos[i];
		memset(info, 0, sizeof(*info));
		info->id = k_kinds[i].id;
		info->type = OBS_SOURCE_TYPE_TRANSITION;
		info->type_data = (void *)&k_kinds[i];
		info->get_name = tr_get_name;
		info->create = tr_create;
		info->destroy = tr_destroy;
		info->update = tr_update;
		info->video_render = tr_video_render;
		info->audio_render = tr_audio_render;
		info->get_properties2 = tr_properties;
		info->get_defaults2 = tr_defaults;
		info->transition_start = tr_start;
		info->video_get_color_space = tr_get_color_space;
		obs_register_source(info);
	}
}

size_t teb_transition_count(void)
{
	return TR_KIND_COUNT;
}

const char *teb_transition_id(size_t i)
{
	return i < TR_KIND_COUNT ? k_kinds[i].id : NULL;
}

const char *teb_transition_name(size_t i)
{
	return i < TR_KIND_COUNT ? obs_module_text(k_kinds[i].name_key) : NULL;
}
