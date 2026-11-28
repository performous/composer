#include "songwriter.hh"
#include <algorithm>
#include <cmath>
#include "config.hh"
#include "util.hh"
#include <cmath>
#include <QTextStream>


void LRCWriter::writeLRC(bool enhancedLRC) const {
	QFile f(path + "/song.lrc");
	if (!f.open(QFile::WriteOnly | QFile::Truncate))
		throw std::runtime_error("Couldn't open target file");

	QTextStream out(&f);
	out.setEncoding(QStringConverter::Utf8);

	// Meta fields
	out << "[ti:" << (s.title.isEmpty() ? "Unknown" : s.title) << "]\n";
	out << "[ar:" << (s.artist.isEmpty() ? "Unknown" : s.artist) << "]\n";
	out << "[re:" << PACKAGE << "]\n";
	out << "[ve:" << VERSION << "]\n";
	if (!s.creator.isEmpty()) out << "[by:" << s.creator << "]\n";

	// Loop through the notes.
	// Plain LRC: one timestamp per phrase.
	// Enhanced LRC: [phrase start] then each syllable is followed by its end time
	// (which is also the start of the next one); when there is a gap before a
	// syllable its start time is written too: [t0]A<t1>B<t2><t3>C<t4>
	const Notes& notes = s.getVocalTrack().notes;
	double lastTime = -1.0;
	bool first = true;
	for (const Note& n: notes) {
		if (n.type == Note::SLEEP) continue;
		if (first || n.lineBreak) {
			out << '\n' << sec2timestamp(n.begin);
			lastTime = n.begin;
			first = false;
		}
		if (!enhancedLRC) {
			out << n.syllable;
			continue;
		}
		if (std::abs(n.begin - lastTime) >= 0.005) out << EnhancedLRCsec2timestamp(n.begin);
		out << n.syllable << EnhancedLRCsec2timestamp(n.end);
		lastTime = n.end;
	}
	out << '\n';
}


namespace {
	/// mm<sep1>ss<sep2>cc with rounding to the nearest centisecond
	QString lrcTime(double sec, QChar sep) {
		long cs = std::lround(std::max(0.0, sec) * 100.0);
		return QString("%1:%2%3%4")
			.arg(cs / 6000, 2, 10, QChar('0'))
			.arg((cs / 100) % 60, 2, 10, QChar('0'))
			.arg(sep)
			.arg(cs % 100, 2, 10, QChar('0'));
	}
}

QString LRCWriter::sec2timestamp(double sec) const { return "[" + lrcTime(sec, '.') + "]"; }

QString LRCWriter::EnhancedLRCsec2timestamp(double sec) const { return "<" + lrcTime(sec, '.') + ">"; }

QString SMMWriter::sec2timestamp(double sec) const { return "[" + lrcTime(sec, ':') + "]"; }

