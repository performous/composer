#pragma once

#include <QScrollBar>
#include <QImage>
#include <functional>

/**
 * @brief Scroll bar that shows an overview of the whole song in its groove.
 *
 * The overview is rendered by a user supplied function into an image of the
 * groove size and cached until update() is called or the widget is resized.
 * The slider is drawn as a translucent window on top of it, using the style's
 * own slider geometry so that what you see is what you can drag.
 */
class ScrollBar : public QScrollBar
{
public:
	using PaintFunction = std::function<void(QPainter&, QRect const&)>;

	ScrollBar(Qt::Orientation orientation, QWidget * parent = nullptr);
	ScrollBar(PaintFunction const&, Qt::Orientation orientation, QWidget * parent = nullptr);

	/// Re-render the overview (call when the content changed)
	void update();

	QSize sizeHint() const override;

protected:
	void paintEvent(QPaintEvent *) override;
	void resizeEvent(QResizeEvent * event) override;

private:
	QRect grooveRect() const;
	QRect sliderRect() const;
	void render();

	PaintFunction m_paintFunction;
	QImage m_background;
};
