#include "songwriter.hh"
#include "config.hh"
#include "util.hh"
#include <cmath>
#include <QTextStream>
#include <QRegularExpression>

void SMMWriter::writeSMM() const {
	// Soramimi: per syllable timing with [] and ':' as the centisecond separator.
	// Each syllable is followed by its end time; the start time is written only
	// at phrase starts and when there is a gap: [t0]A[t1]B[t2][t3]C[t4]
	QString name = (s.artist.isEmpty() && s.title.isEmpty()) ? QString("song") : s.artist + " - " + s.title;
	name.replace(QRegularExpression("[\\\\/:*?\"<>|]"), "_"); // Not allowed in file names on all platforms
	QFile f(path + "/" + name + ".txt");
	if (!f.open(QFile::WriteOnly | QFile::Truncate))
		throw std::runtime_error("Couldn't open target file");

	QTextStream out(&f);
	out.setEncoding(QStringConverter::Utf8);

	const Notes& notes = s.getVocalTrack().notes;
	double lastTime = -1.0;
	bool first = true;
	for (const Note& n: notes) {
		if (n.type == Note::SLEEP) continue;
		if (first || n.lineBreak) {
			if (!first) out << '\n';
			out << sec2timestamp(n.begin);
			first = false;
		} else if (std::abs(n.begin - lastTime) >= 0.005) {
			out << sec2timestamp(n.begin);
		}
		out << n.syllable << sec2timestamp(n.end);
		lastTime = n.end;
	}
	out << '\n';
}
