#include "scrollbar.hh"
#include <algorithm>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QStyle>
#include <QStyleOptionSlider>

ScrollBar::ScrollBar(Qt::Orientation orientation, QWidget * parent)
: QScrollBar(orientation, parent), m_paintFunction([](QPainter&, QRect const&){}) {}

ScrollBar::ScrollBar(PaintFunction const& f, Qt::Orientation orientation, QWidget * parent)
: QScrollBar(orientation, parent), m_paintFunction(f) {}

QSize ScrollBar::sizeHint() const {
	// Leave room for the overview
	QSize s = QScrollBar::sizeHint();
	if (orientation() == Qt::Horizontal) s.setHeight(std::max(s.height(), 34));
	else s.setWidth(std::max(s.width(), 34));
	return s;
}

QRect ScrollBar::grooveRect() const {
	QStyleOptionSlider opt;
	initStyleOption(&opt);
	QRect r = style()->subControlRect(QStyle::CC_ScrollBar, &opt, QStyle::SC_ScrollBarGroove, this);
	return r.isValid() ? r : rect();
}

QRect ScrollBar::sliderRect() const {
	QStyleOptionSlider opt;
	initStyleOption(&opt);
	return style()->subControlRect(QStyle::CC_ScrollBar, &opt, QStyle::SC_ScrollBarSlider, this);
}

void ScrollBar::update() {
	render();
	QScrollBar::update();
}

void ScrollBar::render() {
	const QRect groove = grooveRect();
	if (groove.isEmpty()) return;
	const qreal dpr = devicePixelRatioF();
	m_background = QImage(groove.size() * dpr, QImage::Format_ARGB32_Premultiplied);
	m_background.setDevicePixelRatio(dpr);
	m_background.fill(Qt::transparent);
	QPainter painter(&m_background);
	painter.setRenderHint(QPainter::Antialiasing);
	m_paintFunction(painter, QRect(QPoint(0, 0), groove.size()));
}

void ScrollBar::resizeEvent(QResizeEvent * event) {
	QScrollBar::resizeEvent(event);
	render();
}

void ScrollBar::paintEvent(QPaintEvent*) {
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	const QRect groove = grooveRect();
	const QColor base = palette().color(QPalette::Base);

	// Groove background with the cached overview on top
	painter.fillRect(rect(), palette().color(QPalette::Window));
	QPainterPath groovePath;
	groovePath.addRoundedRect(QRectF(groove).adjusted(0.5, 0.5, -0.5, -0.5), 4, 4);
	painter.fillPath(groovePath, base.darker(115));
	if (!m_background.isNull()) {
		painter.save();
		painter.setClipPath(groovePath);
		painter.drawImage(groove.topLeft(), m_background);
		painter.restore();
	}

	// Visible window
	if (maximum() > minimum()) {
		const QRectF slider = QRectF(sliderRect()).adjusted(0.5, 1.5, -0.5, -1.5);
		QColor fill = palette().color(QPalette::Highlight);
		fill.setAlpha(underMouse() || isSliderDown() ? 70 : 45);
		QColor border = palette().color(QPalette::Highlight);
		border.setAlpha(220);
		painter.setPen(QPen(border, 1.5));
		painter.setBrush(fill);
		painter.drawRoundedRect(slider, 4, 4);
	}
}
