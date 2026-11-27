#include "teb-actions.hpp"

#include <obs-module.h>
#include <obs-frontend-api.h>

#include <QAbstractItemView>
#include <QApplication>
#include <QDateTime>
#include <QDrag>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMainWindow>
#include <QMimeData>
#include <QPainter>
#include <QUrl>
#include <QUrlQuery>

#include <graphics/matrix4.h>
#include <graphics/vec3.h>

#include "teb-catalog.h"
#include "teb-streamview.hpp"
#include "plugin-support.h"

namespace teb {

Actions &Actions::instance()
{
	static Actions *a = new Actions();
	return *a;
}

/* ------------------------------------------------------------- helpers */

namespace {

struct SceneRef {
	obs_source_t *source = nullptr; // owned ref
	obs_scene_t *scene = nullptr;   // borrowed from source
	~SceneRef() { obs_source_release(source); }
};

void currentScene(SceneRef &ref)
{
	ref.source = obs_frontend_preview_program_mode_active() ? obs_frontend_get_current_preview_scene()
								: obs_frontend_get_current_scene();
	ref.scene = ref.source ? obs_scene_from_source(ref.source) : nullptr;
}

QString uniqueSourceName(const QString &base)
{
	QString name = base;
	for (int i = 2;; ++i) {
		obs_source_t *s = obs_get_source_by_name(name.toUtf8().constData());
		if (!s)
			return name;
		obs_source_release(s);
		name = QStringLiteral("%1 %2").arg(base).arg(i);
	}
}

QString uniqueFilterName(obs_source_t *target, const QString &base)
{
	QString name = base;
	for (int i = 2;; ++i) {
		obs_source_t *f = obs_source_get_filter_by_name(target, name.toUtf8().constData());
		if (!f)
			return name;
		obs_source_release(f);
		name = QStringLiteral("%1 %2").arg(base).arg(i);
	}
}

/* Place an item so that its centre is at p (or centred in the canvas). */
void placeItem(obs_sceneitem_t *item, obs_source_t *src, bool hasPoint, QPointF p, int fallbackW, int fallbackH)
{
	obs_video_info ovi = {};
	obs_get_video_info(&ovi);
	const float cw = (float)ovi.base_width;
	const float ch = (float)ovi.base_height;
	float w = (float)obs_source_get_width(src);
	float h = (float)obs_source_get_height(src);
	if (w <= 0 || h <= 0) {
		w = (float)fallbackW;
		h = (float)fallbackH;
	}
	if (!hasPoint)
		p = QPointF(cw / 2.0, ch / 2.0);
	vec2 pos;
	pos.x = (float)p.x() - w / 2.0f;
	pos.y = (float)p.y() - h / 2.0f;
	if (pos.x < 0)
		pos.x = 0;
	if (pos.y < 0)
		pos.y = 0;
	if (w <= cw && pos.x + w > cw)
		pos.x = cw - w;
	if (h <= ch && pos.y + h > ch)
		pos.y = ch - h;
	obs_sceneitem_set_pos(item, &pos);
}

/* Every item of a scene, group children included. */
void forEachItem(obs_scene_t *scene, const std::function<void(obs_sceneitem_t *)> &fn)
{
	struct Ctx {
		const std::function<void(obs_sceneitem_t *)> *fn;
	} ctx{&fn};
	auto cb = [](obs_scene_t *, obs_sceneitem_t *item, void *param) {
		auto *c = static_cast<Ctx *>(param);
		(*c->fn)(item);
		if (obs_sceneitem_is_group(item))
			obs_sceneitem_group_enum_items(
				item,
				[](obs_scene_t *, obs_sceneitem_t *child, void *p) {
					(*static_cast<Ctx *>(p)->fn)(child);
					return true;
				},
				param);
		return true;
	};
	obs_scene_enum_items(scene, cb, &ctx);
}

/* Sources selected in the scene (refs; topmost first). */
QVector<obs_source_t *> selectedSources(obs_scene_t *scene)
{
	QVector<obs_source_t *> out;
	forEachItem(scene, [&out](obs_sceneitem_t *item) {
		if (obs_sceneitem_selected(item))
			out.prepend(obs_source_get_ref(obs_sceneitem_get_source(item)));
	});
	return out;
}

/* Is p (in the item's parent space) inside the item's box? Same test as OBS's
 * preview uses for clicks (box transform maps the unit square to the box). */
bool hitBox(obs_sceneitem_t *item, const vec3 &p)
{
	matrix4 box, inv;
	obs_sceneitem_get_box_transform(item, &box);
	if (!matrix4_inv(&inv, &box))
		return false;
	vec3 t;
	vec3_transform(&t, &p, &inv);
	return t.x >= 0.0f && t.x <= 1.0f && t.y >= 0.0f && t.y <= 1.0f;
}

struct HitData {
	vec3 p;
	obs_sceneitem_t *hit = nullptr; // owned ref
};

/* Topmost visible item under p; inside a group the child under p wins over
 * the group itself. Items are enumerated bottom to top, so the last hit wins. */
bool hitEnum(obs_scene_t *, obs_sceneitem_t *item, void *param)
{
	auto *d = static_cast<HitData *>(param);
	if (!obs_sceneitem_visible(item))
		return true;
	obs_sceneitem_t *found = nullptr;
	if (obs_sceneitem_is_group(item)) {
		matrix4 draw, inv;
		obs_sceneitem_get_draw_transform(item, &draw);
		if (matrix4_inv(&inv, &draw)) {
			HitData child;
			vec3_transform(&child.p, &d->p, &inv);
			obs_sceneitem_group_enum_items(item, hitEnum, &child);
			found = child.hit;
		}
	}
	if (!found && hitBox(item, d->p)) {
		obs_sceneitem_addref(item);
		found = item;
	}
	if (found) {
		if (d->hit)
			obs_sceneitem_release(d->hit);
		d->hit = found;
	}
	return true;
}

obs_sceneitem_t *itemAt(obs_scene_t *scene, QPointF p)
{
	HitData d;
	vec3_set(&d.p, (float)p.x(), (float)p.y(), 0.0f);
	obs_scene_enum_items(scene, hitEnum, &d);
	return d.hit;
}

/* Name shown in a row of OBS's Sources list (the row is an index widget with
 * the name in a QLabel; plain models fall back to the display text). */
QString rowText(QAbstractItemView *view, const QModelIndex &idx)
{
	if (QWidget *w = view->indexWidget(idx)) {
		for (QLabel *l : w->findChildren<QLabel *>())
			if (!l->text().isEmpty())
				return l->text();
	}
	return idx.data(Qt::DisplayRole).toString();
}

QString makePid(const QString &type)
{
	return QStringLiteral("part-%1-%2").arg(type).arg(QDateTime::currentMSecsSinceEpoch(), 0, 36);
}

} // namespace

/* ------------------------------------------------------------ drag start */

QString Actions::urlFor(const CardSpec &spec, QString *name, int *w, int *h) const
{
	StreamView &sv = StreamView::instance();
	if (spec.kind == CardKind::Part) {
		*name = spec.name;
		*w = spec.extra.value("w", 400).toInt();
		*h = spec.extra.value("h", 300).toInt();
		return sv.partUrl(makePid(spec.id), spec.id);
	}
	// Layout (optionally one half: extra["part"] = "bg" / "fg")
	const QString part = spec.extra.value("part").toString();
	*name = spec.name;
	if (part == "bg")
		*name += obs_module_text("SV.Suffix.Bg");
	else if (part == "fg")
		*name += obs_module_text("SV.Suffix.Fg");
	*w = spec.extra.value("w", 1920).toInt();
	*h = spec.extra.value("h", 1080).toInt();
	return sv.overlayUrl(spec.id, part);
}

void Actions::startDrag(Card *card)
{
	const CardSpec &spec = card->spec();
	auto *mime = new QMimeData();

	if ((spec.kind == CardKind::Part || spec.kind == CardKind::Layout) && !StreamView::instance().ready()) {
		if (notify)
			notify(obs_module_text("SV.NotReady"), true);
		delete mime;
		return;
	}
	// Every kind travels as our own MIME type. OBS's main window refuses drags
	// that start inside OBS (OBSBasic::dragEnterEvent checks event->source()),
	// and its URL drop asks for confirmation, so the bundle handles the drop
	// itself (see eventFilter) and creates the source at the drop point.
	QJsonObject o;
	o["kind"] = (int)spec.kind;
	o["id"] = spec.id;
	o["name"] = spec.name;
	o["extra"] = QJsonObject::fromVariantMap(spec.extra);
	mime->setData(kMime, QJsonDocument(o).toJson(QJsonDocument::Compact));

	auto *drag = new QDrag(card);
	drag->setMimeData(mime);

	// translucent ghost of the card (503 style drag ghost)
	const qreal dpr = card->devicePixelRatioF();
	QPixmap pm(card->size() * dpr);
	pm.setDevicePixelRatio(dpr);
	pm.fill(Qt::transparent);
	card->render(&pm, QPoint(), QRegion(), QWidget::DrawChildren);
	QPixmap ghost(pm.size());
	ghost.setDevicePixelRatio(dpr);
	ghost.fill(Qt::transparent);
	{
		QPainter gp(&ghost);
		gp.setOpacity(0.82);
		gp.drawPixmap(0, 0, pm);
	}
	drag->setPixmap(ghost);
	drag->setHotSpot(QPoint(card->width() / 2, card->height() / 2));
	drag->exec(Qt::CopyAction | Qt::LinkAction, Qt::CopyAction);
}

void Actions::activate(const CardSpec &spec)
{
	apply(spec, false, QPointF());
}

/* --------------------------------------------------------- drop target */

void Actions::installDropTarget()
{
	if (installed_)
		return;
	auto *main = static_cast<QMainWindow *>(obs_frontend_get_main_window());
	if (!main)
		return;
	// The preview itself does not accept drops; drag events over it bubble up to
	// the main window (which does), so one filter there sees them all and OBS's
	// own URL / file drop handling stays untouched.
	main->installEventFilter(this);
	// The Sources / Scenes lists get drag events on their viewports (also when
	// their docks float in their own windows), so filter those directly.
	sourcesView_ = main->findChild<QAbstractItemView *>("sources");
	scenesView_ = main->findChild<QAbstractItemView *>("scenes");
	for (QAbstractItemView *v : {sourcesView_.data(), scenesView_.data()})
		if (v)
			v->viewport()->installEventFilter(this);
	obs_log(LOG_INFO, "[dock] drop targets: preview%s%s", sourcesView_ ? " + sources list" : "",
		scenesView_ ? " + scenes list" : "");
	installed_ = true;
}

bool Actions::previewPointToScene(QWidget *preview, const QPoint &globalPos, QPointF *out) const
{
	if (!preview)
		return false;
	const QPoint lp = preview->mapFromGlobal(globalPos);
	if (!preview->rect().contains(lp))
		return false;
	obs_video_info ovi = {};
	if (!obs_get_video_info(&ovi) || !ovi.base_width || !ovi.base_height)
		return false;
	// Same fit as OBS's preview (GetScaleAndCenterPos with a 10px edge).
	const qreal dpr = preview->devicePixelRatioF();
	const qreal edge = 10.0;
	const qreal W = preview->width() * dpr - edge * 2;
	const qreal H = preview->height() * dpr - edge * 2;
	if (W <= 0 || H <= 0)
		return false;
	const qreal bw = ovi.base_width, bh = ovi.base_height;
	const qreal scale = qMin(W / bw, H / bh);
	const qreal ox = (W - bw * scale) / 2.0 + edge;
	const qreal oy = (H - bh * scale) / 2.0 + edge;
	*out = QPointF((lp.x() * dpr - ox) / scale, (lp.y() * dpr - oy) / scale);
	return true;
}

Actions::ScreenTarget Actions::screenTargetAt(QObject *obj, const QPoint &globalPos) const
{
	ScreenTarget t;
	SceneRef sc;
	currentScene(sc);

	// a row of the Scenes list: that scene
	if (scenesView_ && obj == scenesView_->viewport()) {
		const QModelIndex idx = scenesView_->indexAt(scenesView_->viewport()->mapFromGlobal(globalPos));
		if (idx.isValid()) {
			const QString name = rowText(scenesView_, idx);
			obs_source_t *src = obs_get_source_by_name(name.toUtf8().constData());
			if (src && obs_scene_from_source(src)) {
				t.source = src;
				t.inOpenScene = src == sc.source;
			} else {
				obs_source_release(src);
			}
		}
		return t;
	}
	if (!sc.scene)
		return t;

	obs_sceneitem_t *item = nullptr;
	if (sourcesView_ && obj == sourcesView_->viewport()) {
		// a row of the Sources list: that source; below the rows: the scene
		const QModelIndex idx = sourcesView_->indexAt(sourcesView_->viewport()->mapFromGlobal(globalPos));
		if (idx.isValid()) {
			const QString name = rowText(sourcesView_, idx);
			item = obs_scene_find_source_recursive(sc.scene, name.toUtf8().constData());
			if (!item)
				return t; // unknown row: no target
			obs_sceneitem_addref(item);
		}
	} else {
		// the preview: the topmost source under the cursor; empty area: the scene
		auto *main = static_cast<QWidget *>(obs_frontend_get_main_window());
		QWidget *preview = main ? main->findChild<QWidget *>("preview") : nullptr;
		QPointF sp;
		if (!previewPointToScene(preview, globalPos, &sp))
			return t;
		item = itemAt(sc.scene, sp);
	}
	t.item = item;
	t.source = obs_source_get_ref(item ? obs_sceneitem_get_source(item) : sc.source);
	return t;
}

void Actions::releaseTarget(ScreenTarget &t)
{
	obs_source_release(t.source);
	if (t.item)
		obs_sceneitem_release(t.item);
	t = ScreenTarget();
}

void Actions::showTarget(const ScreenTarget &t)
{
	if (!t.inOpenScene) {
		restoreSelection();
		return;
	}
	if (savedScene_ && shown_ == t.item)
		return;
	SceneRef sc;
	currentScene(sc);
	if (!sc.scene)
		return;
	if (!savedScene_) {
		savedScene_ = obs_source_get_ref(sc.source);
		forEachItem(sc.scene, [this](obs_sceneitem_t *item) {
			if (obs_sceneitem_selected(item)) {
				obs_sceneitem_addref(item);
				savedSel_ << item;
			}
		});
	}
	// only the target selected (nothing selected = the whole scene)
	forEachItem(sc.scene, [&t](obs_sceneitem_t *item) { obs_sceneitem_select(item, item == t.item); });
	shown_ = t.item;
}

void Actions::keepSelection()
{
	for (obs_sceneitem_t *item : savedSel_)
		obs_sceneitem_release(item);
	savedSel_.clear();
	obs_source_release(savedScene_);
	savedScene_ = nullptr;
	shown_ = nullptr;
}

void Actions::restoreSelection()
{
	if (!savedScene_)
		return;
	if (obs_scene_t *scene = obs_scene_from_source(savedScene_))
		forEachItem(scene, [this](obs_sceneitem_t *item) {
			obs_sceneitem_select(item, savedSel_.contains(item));
		});
	keepSelection();
}

bool Actions::eventFilter(QObject *obj, QEvent *ev)
{
	const auto t = ev->type();
	if (t == QEvent::DragLeave) {
		restoreSelection(); // the drag left a target: show the old selection again
		return QObject::eventFilter(obj, ev);
	}
	if (t != QEvent::DragEnter && t != QEvent::DragMove && t != QEvent::Drop)
		return QObject::eventFilter(obj, ev);

	auto *de = static_cast<QDropEvent *>(ev);
	if (!de->mimeData() || !de->mimeData()->hasFormat(kMime))
		return QObject::eventFilter(obj, ev); // URL drags etc.: leave them to OBS

	const QJsonObject o = QJsonDocument::fromJson(de->mimeData()->data(kMime)).object();
	CardSpec spec;
	spec.kind = (CardKind)o.value("kind").toInt();
	spec.id = o.value("id").toString();
	spec.name = o.value("name").toString();
	spec.extra = o.value("extra").toObject().toVariantMap();

	const QPoint global = static_cast<QWidget *>(obj)->mapToGlobal(de->position().toPoint());
	const bool onList = (sourcesView_ && obj == sourcesView_->viewport()) ||
			    (scenesView_ && obj == scenesView_->viewport());

	if (spec.kind == CardKind::Screen) {
		if (t == QEvent::DragEnter) {
			// accept the enter so the moves keep coming; each move decides
			de->setDropAction(Qt::CopyAction);
			de->accept();
		}
		ScreenTarget target = screenTargetAt(obj, global);
		if (!target.source) {
			restoreSelection();
			if (t != QEvent::DragEnter)
				de->ignore();
			return true;
		}
		de->setDropAction(Qt::CopyAction);
		de->accept();
		if (t == QEvent::Drop) {
			// the target stays selected; a whole-scene drop restores the selection
			if (target.item)
				keepSelection();
			else
				restoreSelection();
			applyScreen(spec, target.source, !target.item);
		} else {
			showTarget(target);
		}
		releaseTarget(target);
		return true;
	}

	// Everything else is added at the drop point in the preview.
	if (onList)
		return QObject::eventFilter(obj, ev);
	auto *main = static_cast<QWidget *>(obs_frontend_get_main_window());
	QWidget *preview = main ? main->findChild<QWidget *>("preview") : nullptr;
	QPointF sp;
	const bool overPreview = previewPointToScene(preview, global, &sp);

	if (t == QEvent::DragEnter) {
		// Accept the enter so we keep getting moves; each move decides.
		de->setDropAction(Qt::CopyAction);
		de->accept();
		return true;
	}
	if (t == QEvent::DragMove) {
		if (overPreview) {
			de->setDropAction(Qt::CopyAction);
			de->accept();
		} else {
			de->ignore();
		}
		return true;
	}

	// Drop: only onto the preview.
	if (!overPreview) {
		de->ignore();
		return true;
	}
	de->setDropAction(Qt::CopyAction);
	de->accept();
	apply(spec, true, sp);
	return true;
}

/* --------------------------------------------------------------- apply */

void Actions::addBrowserSource(const QString &name, const QString &url, int w, int h, bool toBottom, bool hasPoint,
			       QPointF point)
{
	SceneRef sc;
	currentScene(sc);
	if (!sc.scene)
		return;
	obs_data_t *s = obs_data_create();
	obs_data_set_string(s, "url", url.toUtf8().constData());
	obs_data_set_int(s, "width", w);
	obs_data_set_int(s, "height", h);
	obs_source_t *src = obs_source_create("browser_source", uniqueSourceName(name).toUtf8().constData(), s, nullptr);
	obs_data_release(s);
	if (!src) {
		if (notify)
			notify(obs_module_text("Msg.NoBrowser"), true);
		return;
	}
	obs_sceneitem_t *item = obs_scene_add(sc.scene, src);
	if (item) {
		placeItem(item, src, hasPoint, point, w, h);
		if (toBottom)
			obs_sceneitem_set_order(item, OBS_ORDER_MOVE_BOTTOM);
	}
	obs_source_release(src);
	if (notify)
		notify(QString(obs_module_text("Msg.Added")).arg(name), false);
}

/* Make the transition of this type the current one: reuse one that is already
 * in OBS's transition list, otherwise add it the way OBS's own "+" button does
 * (OBS asks for a name, adds it to the list, makes it current and opens its
 * properties) so it is saved with the scene collection like any other. */
static bool selectTransition(const CardSpec &spec, const std::function<void(const QString &, bool)> &notify)
{
	const QByteArray id = spec.id.toUtf8();
	obs_frontend_source_list list = {};
	obs_frontend_get_transitions(&list);
	obs_source_t *found = nullptr;
	for (size_t i = 0; i < list.sources.num; ++i) {
		obs_source_t *tr = list.sources.array[i];
		if (!found && strcmp(obs_source_get_unversioned_id(tr), id.constData()) == 0)
			found = obs_source_get_ref(tr);
	}
	obs_frontend_source_list_free(&list);

	if (found) {
		obs_frontend_set_current_transition(found);
		if (notify)
			notify(QString(obs_module_text("Msg.TransitionSet")).arg(QString::fromUtf8(obs_source_get_name(found))),
			       false);
		obs_source_release(found);
		return true;
	}
	auto *main = static_cast<QWidget *>(obs_frontend_get_main_window());
	const bool ok = main && QMetaObject::invokeMethod(main, "AddTransition", Qt::DirectConnection,
							  Q_ARG(const char *, id.constData()));
	if (!ok && notify)
		notify(obs_module_text("Msg.TransitionFailed"), true);
	return ok;
}

bool Actions::applyScreen(const CardSpec &spec, obs_source_t *target, bool onScene)
{
	if (!target)
		return false;
	obs_source_t *f = obs_source_create(spec.id.toUtf8().constData(),
					    uniqueFilterName(target, spec.name).toUtf8().constData(), nullptr, nullptr);
	if (!f)
		return false;
	obs_source_filter_add(target, f);
	obs_source_release(f);
	if (notify)
		notify(QString(obs_module_text(onScene ? "Msg.FilterScene" : "Msg.FilterSource"))
			       .arg(spec.name, QString::fromUtf8(obs_source_get_name(target))),
		       false);
	return true;
}

void Actions::activateOnSelection(const CardSpec &spec)
{
	SceneRef sc;
	currentScene(sc);
	if (!sc.scene) {
		if (notify)
			notify(obs_module_text("Msg.NoScene"), true);
		return;
	}
	const QVector<obs_source_t *> sel = selectedSources(sc.scene);
	if (sel.isEmpty() && notify)
		notify(obs_module_text("Msg.NoSelection"), true);
	for (obs_source_t *src : sel) {
		applyScreen(spec, src, false);
		obs_source_release(src);
	}
}

bool Actions::apply(const CardSpec &spec, bool hasPoint, QPointF p)
{
	if (spec.kind == CardKind::Transition)
		return selectTransition(spec, notify);

	if (spec.kind == CardKind::Part || spec.kind == CardKind::Layout) {
		if (!StreamView::instance().ready()) {
			if (notify)
				notify(obs_module_text("SV.NotReady"), true);
			return false;
		}
		QString name;
		int w = 0, h = 0;
		const QString url = urlFor(spec, &name, &w, &h);
		const bool bottom = spec.kind == CardKind::Layout ? spec.extra.value("part").toString() == "bg"
								   : spec.id == "background";
		addBrowserSource(name, url, w, h, bottom, hasPoint, p);
		return true;
	}

	SceneRef sc;
	currentScene(sc);
	if (!sc.scene) {
		if (notify)
			notify(obs_module_text("Msg.NoScene"), true);
		return false;
	}

	if (spec.kind == CardKind::Screen)
		return applyScreen(spec, sc.source, true); // double-click: the whole open scene

	const bool isFont = spec.kind == CardKind::Font;
	obs_data_t *s = obs_data_create();
	obs_data_set_string(s, "effect", spec.id.toUtf8().constData());
	const char *srcId = isFont ? TEB_FONT_SOURCE_ID : TEB_BACKGROUND_SOURCE_ID;
	obs_source_t *src = obs_source_create(srcId, uniqueSourceName(spec.name).toUtf8().constData(), s, nullptr);
	obs_data_release(s);
	if (!src)
		return false;
	obs_sceneitem_t *item = obs_scene_add(sc.scene, src);
	if (item) {
		if (isFont) {
			placeItem(item, src, hasPoint, p, 600, 200);
		} else {
			vec2 zero = {0.0f, 0.0f};
			obs_sceneitem_set_pos(item, &zero);
			obs_sceneitem_set_order(item, OBS_ORDER_MOVE_BOTTOM);
		}
	}
	obs_source_release(src);
	if (notify)
		notify(QString(obs_module_text("Msg.Added")).arg(spec.name), false);
	return true;
}

} // namespace teb
