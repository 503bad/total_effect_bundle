#include "teb-cards.hpp"

#include <QApplication>
#include <QContextMenuEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTextLayout>

namespace teb {

/* ---------------------------------------------------------------- Card */

Card::Card(const CardSpec &spec, QWidget *parent) : QWidget(parent), spec_(spec)
{
	setAttribute(Qt::WA_Hover, true);
	setMouseTracking(true);
	setCursor(Qt::OpenHandCursor);
	QString tip = spec.name;
	if (!spec.tagline.isEmpty())
		tip += "\n" + spec.tagline;
	setToolTip(tip);
}

QSize Card::sizeHint() const
{
	return {style::cardMax, heightFor(style::cardMax)};
}

int Card::heightFor(int width)
{
	// icon area (a bit over half the width) + the fixed name/description band
	return int(width * 0.5) + kBandH + 7;
}

/* Draw text wrapped into at most maxLines lines (word wrap for English,
 * character wrap for Japanese), eliding the last line when it overflows. */
void Card::drawWrapped(QPainter &p, const QFont &f, const QRectF &r, const QString &text, int maxLines)
{
	QTextLayout layout(text, f);
	QTextOption opt;
	opt.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
	layout.setTextOption(opt);
	const QFontMetricsF fm(f);
	const qreal lh = fm.lineSpacing();
	layout.beginLayout();
	QVector<QPair<int, int>> lines;
	int consumed = 0;
	while (lines.size() < maxLines) {
		QTextLine line = layout.createLine();
		if (!line.isValid())
			break;
		line.setLineWidth(r.width());
		lines.push_back({line.textStart(), line.textLength()});
		consumed = line.textStart() + line.textLength();
	}
	layout.endLayout();
	for (int i = 0; i < lines.size(); ++i) {
		QString s = text.mid(lines[i].first, lines[i].second).trimmed();
		if (i == lines.size() - 1 && consumed < text.size())
			s = fm.elidedText(text.mid(lines[i].first), Qt::ElideRight, r.width());
		p.drawText(QRectF(r.left(), r.top() + i * lh, r.width(), lh), Qt::AlignLeft | Qt::AlignVCenter, s);
	}
}

void Card::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);
	p.setRenderHint(QPainter::TextAntialiasing, true);

	const qreal lift = hover_ && !pressed_ ? 3.0 : 0.0;
	QRectF r = QRectF(rect()).adjusted(3, 5, -3, -2);
	r.translate(0, -lift);

	// soft drop shadow (stronger while lifted)
	if (hover_) {
		for (int i = 4; i >= 1; --i) {
			QColor sh(0x3A, 0x3A, 0x40, 10 + (4 - i) * 6);
			p.setPen(Qt::NoPen);
			p.setBrush(sh);
			p.drawRoundedRect(r.translated(0, lift + i * 0.8).adjusted(-i * 0.5, 0, i * 0.5, i * 0.5),
					  style::radius + i * 0.5, style::radius + i * 0.5);
		}
	}

	QPainterPath clip;
	clip.addRoundedRect(r, style::radius, style::radius);
	p.save();
	p.setClipPath(clip);

	// category face
	p.fillRect(r, spec_.cat.face);
	// gentle diagonal sheen so the face is not flat
	QLinearGradient sheen(r.topLeft(), r.bottomRight());
	sheen.setColorAt(0.0, QColor(255, 255, 255, 70));
	sheen.setColorAt(0.55, QColor(255, 255, 255, 0));
	p.fillRect(r, sheen);

	// name + description band (white alpha, stronger on hover), fixed height
	const qreal bandH = qMin<qreal>(kBandH, r.height() * 0.6);
	QRectF band(r.left(), r.bottom() - bandH, r.width(), bandH);

	// thumbnail glyph above the band
	QRectF thumb(r.left(), r.top(), r.width(), r.height() - bandH);
	QFont gf(QString::fromLatin1(style::iconFamily));
	gf.setPixelSize(qBound(22, int(thumb.height() * 0.56), 46));
	gf.setStyleStrategy(QFont::NoFontMerging); // never fall back to colour emoji
	p.setFont(gf);
	p.setPen(spec_.cat.ink);
	p.drawText(thumb, Qt::AlignCenter, spec_.icon);

	p.fillRect(band, QColor(255, 255, 255, hover_ ? 215 : 175));

	QFont nf = font();
	nf.setPixelSize(13);
	nf.setBold(true);
	p.setFont(nf);
	p.setPen(style::ink);
	const QFontMetrics nfm(nf);
	const QRectF nameR(band.left() + 8, band.top() + 6, band.width() - 16, nfm.height());
	p.drawText(nameR, Qt::AlignLeft | Qt::AlignVCenter,
		   nfm.elidedText(spec_.name, Qt::ElideRight, int(nameR.width())));

	if (!spec_.tagline.isEmpty()) {
		QFont tf = font();
		tf.setPixelSize(11);
		p.setFont(tf);
		p.setPen(style::inkSoft);
		const QRectF descR(band.left() + 8, nameR.bottom() + 2, band.width() - 16,
				   band.bottom() - nameR.bottom() - 6);
		drawWrapped(p, tf, descR, spec_.tagline, 2);
	}
	p.restore();

	// border: 1px 18% ink -> 2px ink on hover
	QColor border = style::ink;
	if (hover_) {
		p.setPen(QPen(border, 2.0));
	} else {
		border.setAlphaF(0.18f);
		p.setPen(QPen(border, 1.0));
	}
	p.setBrush(Qt::NoBrush);
	p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), style::radius, style::radius);
}

void Card::enterEvent(QEnterEvent *)
{
	hover_ = true;
	update();
}

void Card::leaveEvent(QEvent *)
{
	hover_ = false;
	pressed_ = false;
	update();
}

void Card::mousePressEvent(QMouseEvent *e)
{
	if (e->button() == Qt::LeftButton) {
		pressed_ = true;
		pressPos_ = e->position().toPoint();
		setCursor(Qt::ClosedHandCursor);
		update();
	}
	QWidget::mousePressEvent(e);
}

void Card::mouseMoveEvent(QMouseEvent *e)
{
	if (pressed_ && (e->buttons() & Qt::LeftButton) &&
	    (e->position().toPoint() - pressPos_).manhattanLength() >= QApplication::startDragDistance()) {
		pressed_ = false;
		setCursor(Qt::OpenHandCursor);
		update();
		emit dragRequested(this);
		return;
	}
	QWidget::mouseMoveEvent(e);
}

void Card::mouseReleaseEvent(QMouseEvent *e)
{
	pressed_ = false;
	setCursor(Qt::OpenHandCursor);
	update();
	QWidget::mouseReleaseEvent(e);
}

void Card::mouseDoubleClickEvent(QMouseEvent *e)
{
	if (e->button() == Qt::LeftButton)
		emit activated(this);
}

void Card::contextMenuEvent(QContextMenuEvent *e)
{
	emit contextRequested(this, e->globalPos());
}

/* ------------------------------------------------------------ CardGrid */

CardGrid::CardGrid(QWidget *parent) : QWidget(parent)
{
	QSizePolicy sp(QSizePolicy::Preferred, QSizePolicy::Preferred);
	sp.setHeightForWidth(true);
	setSizePolicy(sp);
}

void CardGrid::clear()
{
	for (auto &s : sections_) {
		delete s.title;
		delete s.hint;
		for (Card *c : s.cards)
			delete c;
	}
	sections_.clear();
	cards_.clear();
	updateGeometry();
}

void CardGrid::addSection(const QString &title, const QVector<CardSpec> &specs, const QString &hint)
{
	Section s;
	if (!title.isEmpty()) {
		s.title = new QLabel(title, this);
		s.title->setObjectName("tebSection");
		s.title->show();
	}
	if (!hint.isEmpty()) {
		s.hint = new QLabel(hint, this);
		s.hint->setObjectName("tebHint");
		s.hint->setWordWrap(true);
		s.hint->show();
	}
	for (const CardSpec &spec : specs) {
		auto *c = new Card(spec, this);
		c->show();
		s.cards.push_back(c);
		cards_.push_back(c);
		emit cardCreated(c);
	}
	sections_.push_back(s);
	setFilter(filter_);
}

void CardGrid::setFilter(const QString &text)
{
	filter_ = text.trimmed();
	for (auto &s : sections_) {
		for (Card *c : s.cards) {
			const bool match = filter_.isEmpty() || c->spec().name.contains(filter_, Qt::CaseInsensitive) ||
					   c->spec().tagline.contains(filter_, Qt::CaseInsensitive) ||
					   c->spec().id.contains(filter_, Qt::CaseInsensitive);
			c->setVisible(match);
		}
	}
	doLayout(width(), true);
	updateGeometry();
}

int CardGrid::doLayout(int width, bool apply) const
{
	const int pad = style::pad;
	const int gap = style::gap;
	const int avail = qMax(60, width - pad * 2);

	// As many columns as fit at cardMin, cards stretched to fill the row; a
	// very wide dock adds columns so cards never grow past cardMax.
	int cols = qMax(1, (avail + gap) / (style::cardMin + gap));
	int side = (avail - (cols - 1) * gap) / cols;
	while (side > style::cardMax) {
		++cols;
		side = (avail - (cols - 1) * gap) / cols;
	}
	const int cardH = Card::heightFor(side);

	int y = pad;
	for (const auto &s : sections_) {
		QVector<Card *> vis;
		for (Card *c : s.cards)
			if (filter_.isEmpty() || !c->isHidden())
				vis.push_back(c);
		const bool empty = vis.isEmpty() && !filter_.isEmpty();
		if (s.title) {
			if (apply)
				s.title->setVisible(!empty);
			if (!empty) {
				const int h = s.title->sizeHint().height();
				if (apply)
					s.title->setGeometry(pad, y, avail, h);
				y += h + 4;
			}
		}
		if (s.hint) {
			if (apply)
				s.hint->setVisible(!empty);
			if (!empty) {
				const int h = s.hint->heightForWidth(avail);
				if (apply)
					s.hint->setGeometry(pad, y, avail, h);
				y += h + 6;
			}
		}
		for (int i = 0; i < vis.size(); ++i) {
			const int row = i / cols;
			const int col = i % cols;
			if (apply)
				vis[i]->setGeometry(pad + col * (side + gap), y + row * (cardH + gap), side, cardH);
		}
		if (!vis.isEmpty()) {
			const int rows = (int(vis.size()) + cols - 1) / cols;
			y += rows * cardH + (rows - 1) * gap + gap * 2;
		}
	}
	return y + pad;
}

int CardGrid::heightForWidth(int w) const
{
	return doLayout(w, false);
}

QSize CardGrid::sizeHint() const
{
	const int w = width() > 0 ? width() : 320;
	return {w, heightForWidth(w)};
}

void CardGrid::resizeEvent(QResizeEvent *)
{
	doLayout(width(), true);
}

} // namespace teb
