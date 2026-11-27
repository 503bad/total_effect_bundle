/*
 * Total Effect Bundle - the dock.
 *
 * Layout follows 503_bad_studio's hub: white header (logo, title, status
 * pill), text tabs with a light-red underline on the active one, then a body
 * of card grids on the "sub" background, and a toast for feedback.
 */
#pragma once

#include <QPointer>
#include <QWidget>
#include <QVector>

class QLabel;
class QLineEdit;
class QStackedWidget;
class QPushButton;
class QTimer;
class QCefWidget;
struct QCef;
struct QCefCookieManager;

namespace teb {

class CardGrid;
class Card;

void createDock();

class TabBar : public QWidget {
	Q_OBJECT
public:
	explicit TabBar(QWidget *parent = nullptr);
	void addTab(const QString &text);
	int current() const { return current_; }
	void setCurrent(int i);
	QSize sizeHint() const override;

signals:
	void currentChanged(int);

protected:
	void paintEvent(QPaintEvent *) override;
	void mouseMoveEvent(QMouseEvent *) override;
	void mousePressEvent(QMouseEvent *) override;
	void leaveEvent(QEvent *) override;

private:
	QVector<QRect> rects() const;
	QStringList tabs_;
	int current_ = 0;
	int hover_ = -1;
};

class StatusPill : public QWidget {
	Q_OBJECT
public:
	explicit StatusPill(QWidget *parent = nullptr);
	void set(const QString &text, const QColor &bg, const QColor &fg);
	QSize sizeHint() const override;

protected:
	void paintEvent(QPaintEvent *) override;

private:
	QString text_;
	QColor bg_, fg_;
};

class Dock : public QWidget {
	Q_OBJECT
public:
	explicit Dock(QWidget *parent = nullptr);
	void debugShowTab(int i); // TEB_DEBUG_GRAB=<dir> also saves the dock as tab-<i>.png
	void debugEditor();

private slots:
	void onEditorTitle(const QString &title);

private:
	QWidget *makeHeader();
	QWidget *makeGridPage(CardGrid **grid);
	QWidget *makePartsPage();
	QWidget *makeHelpPage();
	void ensureEditor();
	void setupEditorBridge(QCefWidget *w);
	void pumpMic();
	void openLargeEditor();
	void addActiveLayout(const QString &part);
	static constexpr int kPartsTab = 4; // tab order: font, background, screen, transition, parts, help
	void buildParts();
	void buildFont();
	void buildScreen();
	void buildBackground();
	void buildTransitions();
	void refreshLayouts();
	void wireCard(Card *c);
	void cardMenu(Card *c, const QPoint &pos);
	void onStreamViewState();
	void toast(const QString &text, bool error);
	void applyFilter();

	TabBar *tabs_ = nullptr;
	QStackedWidget *stack_ = nullptr;
	QLineEdit *search_ = nullptr;
	StatusPill *pill_ = nullptr;
	CardGrid *partsGrid_ = nullptr;
	CardGrid *fontGrid_ = nullptr;
	CardGrid *screenGrid_ = nullptr;
	CardGrid *bgGrid_ = nullptr;
	CardGrid *trGrid_ = nullptr;
	QLabel *toast_ = nullptr;
	QTimer *toastTimer_ = nullptr;
	QLabel *svStatus_ = nullptr;
	QLabel *svUrl_ = nullptr;
	QPushButton *svEditor_ = nullptr;
	QPushButton *svCopy_ = nullptr;
	QStackedWidget *editorStack_ = nullptr;
	QWidget *editorHost_ = nullptr;
	QLabel *editorMsg_ = nullptr;
	QCef *cef_ = nullptr;
	QCefCookieManager *cookies_ = nullptr;
	QCefWidget *editor_ = nullptr;
	QPointer<QWidget> micClient_;   // editor page fed with OBS audio
	QTimer *micTimer_ = nullptr;
	QString bridgeJs_;              // data/editor-bridge.js
	QWidget *largeWin_ = nullptr;
};

} // namespace teb
