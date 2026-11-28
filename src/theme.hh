#pragma once

#include <QColor>
#include "notes.hh"

class QApplication;
class QWidget;

/// Colors and application wide look. The note graph is always dark; the rest of
/// the UI follows either the built-in dark palette or the system palette.
namespace Theme {
	// Note graph
	inline QColor graphBg() { return QColor(0x15, 0x17, 0x1c); }
	inline QColor rowNatural() { return QColor(0x1a, 0x1d, 0x23); }
	inline QColor rowSharp() { return QColor(0x13, 0x15, 0x19); }
	inline QColor gridLine() { return QColor(255, 255, 255, 14); }
	inline QColor gridLineMajor() { return QColor(255, 255, 255, 34); }
	inline QColor octaveLine() { return QColor(0x3d, 0x42, 0x50); }
	inline QColor dimText() { return QColor(0x8b, 0x92, 0xa3); }
	inline QColor text() { return QColor(0xe6, 0xe8, 0xee); }

	inline QColor accent() { return QColor(0xf0, 0xb2, 0x3c); }
	inline QColor selection() { return QColor(0x5b, 0x8d, 0xef); }
	inline QColor playhead() { return QColor(0xff, 0x5a, 0x5f); }
	inline QColor pitch() { return QColor(0xff, 0xd8, 0x4d); }
	inline QColor pitchSecondary() { return QColor(0x4d, 0xd0, 0xe1); }

	/// Base color of a note body by type
	inline QColor noteColor(Note::Type type) {
		switch (type) {
			case Note::GOLDEN: return QColor(0xf0, 0xb2, 0x3c);
			case Note::FREESTYLE: return QColor(0x3f, 0xb9, 0x50);
			default: return QColor(0x5b, 0x8d, 0xef);
		}
	}

	/// Scientific pitch name of a Composer note number (24 = C4)
	QString noteName(int note);

	/// Apply the dark palette (true) or restore the platform palette (false)
	void apply(QApplication& app, bool dark);

	/// Flash a widget (e.g. a help label) through the application style sheet,
	/// instead of a per-widget style sheet that would override the theme
	void setHighlighted(QWidget* widget, bool state);
}
