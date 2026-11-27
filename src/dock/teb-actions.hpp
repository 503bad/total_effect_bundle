/*
 * Total Effect Bundle - what happens when a card is dragged / double-clicked.
 *
 *  Every card is dragged as a private MIME type. An event filter on the OBS
 *  main window accepts it over the preview and creates the item at the drop
 *  point (OBS's own drop handler refuses drags that start inside OBS, and its
 *  URL drop asks for confirmation):
 *    Part / Layout : browser source (StreamView part.html / overlay URL)
 *    Font / Background : flame_text_source / background_effect_source
 *    Screen        : filter on what is under the drop point: the topmost
 *                    source in the preview (groups included), a row of the
 *                    Sources list, a row of the Scenes list; empty preview
 *                    area = the whole scene. While dragging, the target
 *                    source is shown selected (restored if the drag ends
 *                    elsewhere).
 *  Double-click / context menu: the same, into the current scene (centred);
 *  a screen effect goes onto the whole open scene.
 */
#pragma once

#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QString>
#include <QVector>
#include <functional>

#include "teb-cards.hpp"

class QWidget;
class QAbstractItemView;
struct obs_source;
struct obs_scene_item;

namespace teb {

inline constexpr const char *kMime = "application/x-total-effect-bundle";

class Actions : public QObject {
	Q_OBJECT
public:
	static Actions &instance();

	/* Install the drop filter on the OBS main window (once). */
	void installDropTarget();

	void startDrag(Card *card);
	void activate(const CardSpec &spec);
	/* Screen effect onto the source(s) selected in the open scene. */
	void activateOnSelection(const CardSpec &spec);

	/* Add a StreamView layout / part as a browser source to the current scene. */
	void addBrowserSource(const QString &name, const QString &url, int w, int h, bool toBottom,
			      bool hasPoint = false, QPointF point = QPointF());

	/* Feedback line shown in the dock ("「炎」を追加しました"). */
	std::function<void(const QString &, bool error)> notify;

protected:
	bool eventFilter(QObject *obj, QEvent *ev) override;

private:
	Actions() = default;
	bool apply(const CardSpec &spec, bool hasPoint, QPointF scenePoint);
	QString urlFor(const CardSpec &spec, QString *name, int *w, int *h) const;
	bool previewPointToScene(QWidget *preview, const QPoint &globalPos, QPointF *out) const;

	/* Where a screen effect dropped at globalPos would go. */
	struct ScreenTarget {
		struct obs_source *source = nullptr;   // owned ref; null = no target here
		struct obs_scene_item *item = nullptr; // owned ref; null = a whole scene
		bool inOpenScene = true;               // item/scene belongs to the open scene
	};
	ScreenTarget screenTargetAt(QObject *obj, const QPoint &globalPos) const;
	static void releaseTarget(ScreenTarget &t);
	bool applyScreen(const CardSpec &spec, struct obs_source *target, bool onScene);

	/* Drag feedback: show the target as the OBS selection, restore after. */
	void showTarget(const ScreenTarget &t);
	void restoreSelection();
	void keepSelection();

	bool installed_ = false;
	QPointer<QAbstractItemView> sourcesView_, scenesView_;
	QVector<struct obs_scene_item *> savedSel_; // owned refs
	struct obs_source *savedScene_ = nullptr;   // owned ref; set while showing
	const void *shown_ = nullptr;               // item currently shown (identity only)
};

} // namespace teb
