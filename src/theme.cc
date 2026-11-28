#include "theme.hh"

#include <QApplication>
#include <QPalette>
#include <QStyle>
#include <QStyleFactory>
#include <QWidget>

namespace {
	QString g_platformStyle;
	QPalette g_platformPalette;
	bool g_saved = false;

	/// Rules used by both themes. The object names are repeated so that the
	/// highlight wins over the dark theme's rule for those labels.
	const char* const commonStyleSheet = R"(
QLabel[highlighted="true"], QLabel#lblPlayback[highlighted="true"], QLabel#lblTiming[highlighted="true"],
QLabel#lblTools[highlighted="true"], QLabel#lblNoteProperties[highlighted="true"] {
	background-color: #e5484d; color: white; font-weight: bold;
}
)";

	const char* const darkStyleSheet = R"(
QToolTip { color: #e6e8ee; background: #262a33; border: 1px solid #343945; padding: 4px; }
QTabWidget::pane { border: 1px solid #343945; border-radius: 6px; top: -1px; }
QTabBar::tab { background: transparent; color: #8b92a3; padding: 6px 14px; border: none; border-bottom: 2px solid transparent; }
QTabBar::tab:selected { color: #e6e8ee; border-bottom: 2px solid #f0b23c; }
QTabBar::tab:hover:!selected { color: #e6e8ee; }
QPushButton { background: #262a33; border: 1px solid #343945; border-radius: 6px; padding: 5px 12px; color: #e6e8ee; }
QPushButton:hover { background: #2e333e; border-color: #4a5160; }
QPushButton:pressed { background: #1d2027; }
QPushButton:disabled { color: #5a6070; background: #1d2027; border-color: #262a33; }
QPushButton#cmdPlay { background: #f0b23c; color: #15171c; border: none; font-weight: bold; }
QPushButton#cmdPlay:hover { background: #ffc457; }
QLineEdit, QComboBox { background: #15171c; border: 1px solid #343945; border-radius: 5px; padding: 3px 6px; selection-background-color: #5b8def; }
QLineEdit:focus, QComboBox:focus { border-color: #5b8def; }
QLabel#lblPlayback, QLabel#lblTiming, QLabel#lblTools, QLabel#lblNoteProperties { color: #f0b23c; font-weight: bold; }
QSlider::groove:horizontal { height: 4px; background: #343945; border-radius: 2px; }
QSlider::sub-page:horizontal { background: #f0b23c; border-radius: 2px; }
QSlider::handle:horizontal { background: #e6e8ee; width: 14px; margin: -6px 0; border-radius: 7px; }
QScrollArea#noteGraphScroller { border: 1px solid #343945; border-radius: 4px; }
QStatusBar { color: #8b92a3; }
QCheckBox::indicator { width: 14px; height: 14px; border: 1px solid #5a6070; border-radius: 4px; background: #15171c; }
QCheckBox::indicator:hover { border-color: #8b92a3; }
QCheckBox::indicator:checked { background: #f0b23c; border-color: #f0b23c; }
QCheckBox::indicator:disabled { border-color: #343945; background: #1d2027; }
QCheckBox::indicator:checked:disabled { background: #6b5a35; border-color: #6b5a35; }
QToolBar { background: #1d2027; border: none; border-bottom: 1px solid #262a33; spacing: 3px; padding: 3px 6px; }
QToolBar::separator { width: 1px; background: #343945; margin: 4px 6px; }
QToolButton { border: 1px solid transparent; border-radius: 6px; padding: 4px; }
QToolButton:hover { background: #262a33; border-color: #343945; }
QToolButton:pressed { background: #15171c; }
QToolButton::menu-indicator { image: none; }
QLabel#timeLabel { color: #f0b23c; }
QMenu::separator { height: 1px; background: #343945; margin: 4px 8px; }
)";
}

QString Theme::noteName(int note) {
	static const char* const names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
	const int pc = ((note % 12) + 12) % 12;
	const int octave = (note - pc) / 12 + 2; // Composer note 0 is C2
	return QString("%1%2").arg(names[pc]).arg(octave);
}

void Theme::apply(QApplication& app, bool dark) {
	if (!g_saved) {
		g_platformStyle = app.style()->name();
		g_platformPalette = app.palette();
		g_saved = true;
	}
	if (!dark) {
		app.setStyleSheet(commonStyleSheet);
		if (QStyle* s = QStyleFactory::create(g_platformStyle)) app.setStyle(s);
		app.setPalette(g_platformPalette);
		return;
	}
	app.setStyle(QStyleFactory::create("Fusion"));
	QPalette p;
	const QColor bg(0x1d, 0x20, 0x27), base(0x15, 0x17, 0x1c), alt(0x26, 0x2a, 0x33);
	const QColor fg(0xe6, 0xe8, 0xee), dim(0x8b, 0x92, 0xa3);
	p.setColor(QPalette::Window, bg);
	p.setColor(QPalette::WindowText, fg);
	p.setColor(QPalette::Base, base);
	p.setColor(QPalette::AlternateBase, alt);
	p.setColor(QPalette::ToolTipBase, alt);
	p.setColor(QPalette::ToolTipText, fg);
	p.setColor(QPalette::PlaceholderText, dim);
	p.setColor(QPalette::Text, fg);
	p.setColor(QPalette::Button, alt);
	p.setColor(QPalette::ButtonText, fg);
	p.setColor(QPalette::BrightText, Theme::playhead());
	p.setColor(QPalette::Light, QColor(0x34, 0x39, 0x45));
	p.setColor(QPalette::Midlight, QColor(0x2e, 0x33, 0x3e));
	p.setColor(QPalette::Mid, QColor(0x26, 0x2a, 0x33));
	p.setColor(QPalette::Dark, QColor(0x10, 0x12, 0x16));
	p.setColor(QPalette::Shadow, Qt::black);
	p.setColor(QPalette::Highlight, Theme::selection());
	p.setColor(QPalette::HighlightedText, Qt::white);
	p.setColor(QPalette::Link, Theme::selection());
	p.setColor(QPalette::LinkVisited, Theme::selection().lighter(120));
	for (auto role: {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
		p.setColor(QPalette::Disabled, role, QColor(0x5a, 0x60, 0x70));
	p.setColor(QPalette::Disabled, QPalette::Highlight, QColor(0x34, 0x39, 0x45));
	app.setPalette(p);
	app.setStyleSheet(QString(darkStyleSheet) + commonStyleSheet);
}

void Theme::setHighlighted(QWidget* widget, bool state) {
	if (widget->property("highlighted").toBool() == state) return;
	widget->setProperty("highlighted", state);
	// Dynamic properties are only re-evaluated by the style sheet on a re-polish
	widget->style()->unpolish(widget);
	widget->style()->polish(widget);
	widget->update();
}
