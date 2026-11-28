#include <QMouseEvent>
#include <QResizeEvent>
#include <QToolTip>
#include <QPainter>
#include <QMenu>
#include <iostream>
#include "notelabel.hh"
#include "notegraphwidget.hh"
#include "theme.hh"
#include <algorithm>

namespace {
	static const int text_margin = 3; // Margin of the label texts
}

const int NoteLabel::render_delay = 300; // How many ms to wait before updating pixmap after some action
const int NoteLabel::resize_margin = 5; // How many pixels is the resize area
const double NoteLabel::default_length = 0.5; // The preferred size of notes
const double NoteLabel::min_length = 0.05; // How many seconds minimum

NoteLabel::NoteLabel(const Note &note, QWidget *parent, bool floating)
	: QLabel(parent), m_note(note), m_selected(false), m_floating(floating), m_resizing(0), m_hotspot()
{
	setFixedHeight(labelHeight());
	setAttribute(Qt::WA_TranslucentBackground);
	updateLabel();
	setMouseTracking(true);
	hide();
	// We don't want to show the widget and create the pixmap as that is slow.
	// Since the undo-framework relies on rapidly creating and deleting NoteLabels,
	// this is a necessity to get adequete performance. NoteGraphWidget creates the
	// pixmaps later on once the final NoteLabels have been found.
}

int NoteLabel::labelHeight()
{
	static const int h = [] {
		QFont font;
		font.setPointSizeF(font.pointSizeF() * 0.9);
		return std::max(18, QFontMetrics(font).height() + 2 * text_margin);
	}();
	return h;
}

void NoteLabel::updatePixmap()
{
	if (isHidden()) return;
	NoteGraphWidget *ngw = qobject_cast<NoteGraphWidget*>(parent());
	QSize size(100, labelHeight());
	if (ngw) size.setWidth(std::max(2, ngw->s2px(m_note.length())));

	// Render at device resolution for crisp text and outlines
	const qreal dpr = devicePixelRatioF();
	QImage image(size * dpr, QImage::Format_ARGB32_Premultiplied);
	image.setDevicePixelRatio(dpr);
	image.fill(Qt::transparent);

	const QColor base = Theme::noteColor(m_note.type);
	{
		QPainter painter(&image);
		painter.setRenderHint(QPainter::Antialiasing);
		painter.setRenderHint(QPainter::TextAntialiasing);
		const QRectF body = QRectF(QPointF(0, 0), QSizeF(size)).adjusted(0.75, 0.75, -0.75, -0.75);
		const qreal radius = std::min(body.height() / 2.0, 7.0);

		// Body: translucent so that the pitch curve below stays visible.
		// Floating notes (automatically placed, not timed yet) are fainter.
		QLinearGradient gradient(0, 0, 0, size.height());
		const int alpha = m_floating ? 60 : (isSelected() ? 190 : 120);
		QColor top = base.lighter(135); top.setAlpha(alpha);
		QColor bottom = base.darker(115); bottom.setAlpha(alpha);
		gradient.setColorAt(0.0, top);
		gradient.setColorAt(1.0, bottom);

		QPen outline(isSelected() ? QColor(Qt::white) : base.lighter(150), isSelected() ? 2.0 : 1.2);
		if (m_floating && !isSelected()) outline.setStyle(Qt::DashLine);
		painter.setPen(outline);
		painter.setBrush(gradient);
		painter.drawRoundedRect(body, radius, radius);

		// Phrase start marker
		if (m_note.lineBreak) {
			painter.setPen(Qt::NoPen);
			painter.setBrush(Theme::accent());
			painter.drawRoundedRect(QRectF(0, 0, 4, size.height()), 2, 2);
		}

		// Lyric, elided when the note is too short
		QFont font;
		font.setPointSizeF(font.pointSizeF() * 0.9);
		if (isSelected()) font.setBold(true);
		painter.setFont(font);
		const QRect textRect(QPoint(text_margin + (m_note.lineBreak ? 3 : 0), 0),
		  QSize(size.width() - 2 * text_margin - (m_note.lineBreak ? 3 : 0), size.height()));
		const QString text = QFontMetrics(font).elidedText(lyric().trimmed(), Qt::ElideRight, textRect.width());
		painter.setPen(QColor(0, 0, 0, 120)); // Subtle shadow for contrast on the pitch curve
		painter.drawText(textRect.translated(0, 1), Qt::AlignCenter, text);
		painter.setPen(m_floating ? Theme::text().darker(115) : QColor(Qt::white));
		painter.drawText(textRect, Qt::AlignCenter, text);
	}

	setPixmap(QPixmap::fromImage(image));
	updateTips();
	show();
}

void NoteLabel::setSelected(bool state) {
	if (m_selected != state) {
		m_selected = state;
		QTimer::singleShot(50, this, SLOT(updatePixmap())); // Quick update needed here for box selection
		if (!m_selected) {
			startResizing(0); // Reset
			startDragging(QPoint()); // Reset
		}
	}
}

void NoteLabel::resizeEvent(QResizeEvent *) { updatePixmap(); }

void NoteLabel::moveEvent(QMoveEvent *) { updateTips(); }

void NoteLabel::mouseMoveEvent(QMouseEvent *event)
{
	NoteGraphWidget* ngw = qobject_cast<NoteGraphWidget*>(parent());
	if (m_resizing != 0 && ngw) {
		// Resizing
		double diffsecs = ngw->px2s(event->position().toPoint().x());
		if (m_resizing < 0) m_note.begin += diffsecs;  // Left side
		else m_note.end += diffsecs - m_note.length(); // Right side
		// Enforce minimum size
		if (m_note.length() < min_length) {
			if (m_resizing < 0) m_note.begin = m_note.end - min_length; // Left side
			else m_note.end = m_note.begin + min_length; // Right side
		}
		updateLabel();
		ngw->updateNotes(m_resizing > 0);

	} else if (!m_hotspot.isNull() && ngw) {
		// Moving
		QPoint newpos = pos() + event->position().toPoint() - m_hotspot;
		double ds = ngw->px2s(event->position().toPoint().x() - m_hotspot.x());
		int dn = ngw->px2n(event->position().toPoint().y()) - ngw->px2n(m_hotspot.y());
		NoteLabels& labels = ngw->selectedNotes();
		for (int i = 0; i < labels.size(); ++i) {
			NoteLabel *nl = labels[i];
			nl->note().begin += ds;
			nl->note().end += ds;
			nl->note().note += dn;
			nl->updateLabel();
		}
		ngw->updateNotes((event->position().toPoint() - m_hotspot).x() < 0);
		// Check if we need a new hotspot, because the note was constrained
		if (pos().x() != newpos.x()) m_hotspot = event->position().toPoint();

	} else {
		// Hover cursors
		if (event->position().toPoint().x() < NoteLabel::resize_margin || event->position().toPoint().x() > width() - NoteLabel::resize_margin) {
			setCursor(QCursor(Qt::SizeHorCursor));
		} else {
			setCursor(QCursor(Qt::OpenHandCursor));
		}
	}
	QToolTip::showText(event->globalPosition().toPoint(), toolTip(), this);
	event->ignore(); // Propagate event to parent
}

void NoteLabel::startResizing(int dir)
{
	m_resizing = dir;
	m_hotspot = QPoint(); // Reset
	if (dir != 0) setCursor(QCursor(Qt::SizeHorCursor));
	else setCursor(QCursor());
}

void NoteLabel::startDragging(const QPoint& point)
{
	m_hotspot = point;
	m_resizing = 0;

	if (!point.isNull()) setCursor(QCursor(Qt::ClosedHandCursor));
	else setCursor(QCursor());
}

void NoteLabel::updateLabel()
{
	NoteGraphWidget* ngw = qobject_cast<NoteGraphWidget*>(parent());
	if (ngw) {
		// Update label geometry
		resize(ngw->s2px(m_note.length()), height());
		move(ngw->s2px(m_note.begin), ngw->n2px(m_note.note) - height() / 2);
	}
}

void NoteLabel::updateTips()
{
	setToolTip(description(true));
	setStatusTip(description(false));
	setWhatsThis(description(true));
}

QString NoteLabel::description(bool multiline) const
{
	MusicalScale ms;
	return QString("Syllable: \"%2\"%1Type: %3%1Note: %4 (%5)%1%6 s - %7 s (= %8 s)")
		.arg(multiline ? "\n" : ", ")
		.arg(lyric())
		.arg(m_note.typeString())
		.arg(ms.getNoteStr(ms.getNoteFreq(m_note.note)))
		.arg(m_note.note)
		.arg(QString::number(m_note.begin, 'f', 4))
		.arg(QString::number(m_note.end, 'f', 4))
		.arg(QString::number(m_note.length(), 'f', 4)
		);
}

NoteLabel::operator Operation() const
{
	Operation op("NEW", -1); // -1 for id means auto-calculate based on position
	op << m_note.syllable << m_note.begin << m_note.end << m_note.note << m_floating << m_note.lineBreak << m_note.getTypeInt();
	return op;
}
