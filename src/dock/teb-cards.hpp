/*
 * Total Effect Bundle - card grid (503_bad_studio module-picker style):
 * icon area on the category colour + a white band with the name and a
 * 2-line description.
 */
#pragma once

#include <QWidget>
#include <QString>
#include <QVariantMap>
#include <QVector>
#include <QPointer>
#include <functional>

#include "teb-style.hpp"

class QLabel;
class QPainter;

namespace teb {

enum class CardKind {
	Part,       // StreamView part         -> browser source
	Layout,     // saved StreamView layout -> browser source
	Font,       // flame_text_source with an effect
	Screen,     // video filter
	Background, // background_effect_source with an effect
	Transition, // scene transition (teb_tr_*)
};

struct CardSpec {
	CardKind kind = CardKind::Font;
	QString id;      // effect id / filter id / part type / layout id
	QString name;    // shown on the card
	QString tagline; // second line on the card
	QString icon;    // big glyph in the thumbnail area
	style::Cat cat = style::catUtility;
	QVariantMap extra; // e.g. part default size, layout canvas
};

class Card : public QWidget {
	Q_OBJECT
public:
	explicit Card(const CardSpec &spec, QWidget *parent = nullptr);
	const CardSpec &spec() const { return spec_; }
	QSize sizeHint() const override;

	/* Height of a card of the given width (icon area + name/description band). */
	static int heightFor(int width);
	static constexpr int kBandH = 58; // name (13px) + 2 description lines (11px)
	static void drawWrapped(QPainter &p, const QFont &f, const QRectF &r, const QString &text, int maxLines);

signals:
	void dragRequested(teb::Card *card);
	void activated(teb::Card *card);
	void contextRequested(teb::Card *card, const QPoint &globalPos);

protected:
	void paintEvent(QPaintEvent *) override;
	void enterEvent(QEnterEvent *) override;
	void leaveEvent(QEvent *) override;
	void mousePressEvent(QMouseEvent *) override;
	void mouseMoveEvent(QMouseEvent *) override;
	void mouseReleaseEvent(QMouseEvent *) override;
	void mouseDoubleClickEvent(QMouseEvent *) override;
	void contextMenuEvent(QContextMenuEvent *) override;

private:
	CardSpec spec_;
	bool hover_ = false;
	bool pressed_ = false;
	QPoint pressPos_;
};

/* A vertically growing grid of titled sections of square cards. */
class CardGrid : public QWidget {
	Q_OBJECT
public:
	explicit CardGrid(QWidget *parent = nullptr);

	void clear();
	void addSection(const QString &title, const QVector<CardSpec> &cards, const QString &hint = QString());
	void setFilter(const QString &text);
	QVector<Card *> cards() const { return cards_; }

	bool hasHeightForWidth() const override { return true; }
	int heightForWidth(int w) const override;
	QSize sizeHint() const override;

signals:
	void cardCreated(teb::Card *card);

protected:
	void resizeEvent(QResizeEvent *) override;

private:
	struct Section {
		QLabel *title = nullptr;
		QLabel *hint = nullptr;
		QVector<Card *> cards;
	};
	int doLayout(int width, bool apply) const;

	QVector<Section> sections_;
	QVector<Card *> cards_;
	QString filter_;
};

} // namespace teb
