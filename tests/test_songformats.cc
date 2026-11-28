// Round-trip tests for the song file formats: parse a reference UltraStar TXT,
// export it in every supported format, parse the result again and compare.
//
// Usage: test_songformats <directory with test data>

#include "song.hh"
#include "songwriter.hh"
#include "textcodecselector.hh"

#include <QCoreApplication>
#include <QDir>
#include <QTemporaryDir>
#include <cmath>
#include <functional>
#include <iostream>

namespace {
	int g_failures = 0;
	int g_checks = 0;

	void check(bool ok, QString const& what) {
		++g_checks;
		if (!ok) {
			++g_failures;
			std::cerr << "  FAIL: " << what.toStdString() << std::endl;
		}
	}

	Notes realNotes(Song const& s) {
		Notes out;
		for (Note const& n: s.getVocalTrack().notes) if (n.type != Note::SLEEP) out.push_back(n);
		return out;
	}

	struct Tolerance {
		double time;        ///< Max timing difference in seconds
		bool pitch;         ///< Compare pitch
		bool syllables;     ///< Compare syllables one by one
		bool phrases;       ///< Compare phrase starts (line breaks)
	};

	void compare(QString const& name, Notes const& ref, Notes const& got, Tolerance tol) {
		check(ref.size() == got.size(), QString("%1: note count %2 != %3").arg(name).arg(got.size()).arg(ref.size()));
		if (ref.size() != got.size()) return;
		for (std::size_t i = 0; i < ref.size(); ++i) {
			Note const& a = ref[i];
			Note const& b = got[i];
			const QString where = QString("%1 note %2 (%3)").arg(name).arg(i).arg(a.syllable);
			if (tol.syllables) check(a.syllable == b.syllable, where + QString(": syllable '%1'").arg(b.syllable));
			if (tol.pitch) check(a.note == b.note, where + QString(": pitch %1 != %2").arg(b.note).arg(a.note));
			if (tol.time >= 0) {
				check(std::abs(a.begin - b.begin) <= tol.time, where + QString(": begin %1 != %2").arg(b.begin).arg(a.begin));
				check(std::abs(a.end - b.end) <= tol.time, where + QString(": end %1 != %2").arg(b.end).arg(a.end));
			}
			if (tol.phrases) check(a.lineBreak == b.lineBreak, where + ": phrase start differs");
		}
	}

	/// Runs a writer into a fresh directory and parses the given output file
	void roundTrip(QString const& name, Song const& src, std::function<void(QString const&)> write,
	  QString const& outFile, Tolerance tol) {
		std::cout << "- " << name.toStdString() << std::endl;
		QTemporaryDir dir;
		try {
			write(dir.path());
			Song parsed(dir.path() + "/", outFile);
			check(parsed.title == src.title, name + ": title '" + parsed.title + "'");
			check(parsed.artist == src.artist, name + ": artist '" + parsed.artist + "'");
			compare(name, realNotes(src), realNotes(parsed), tol);
		} catch (std::exception const& e) {
			check(false, name + ": exception " + e.what());
		}
	}

	QString phraseText(Notes const& notes, std::size_t& i) {
		QString text;
		do { text += notes[i].syllable; } while (++i < notes.size() && !notes[i].lineBreak);
		return text.trimmed();
	}
}

int main(int argc, char** argv) {
	QCoreApplication app(argc, argv);
	if (argc < 2) { std::cerr << "Usage: " << argv[0] << " <test data dir>" << std::endl; return 2; }
	const QString data = QDir(QString::fromLocal8Bit(argv[1])).absolutePath() + "/";

	Song src(data, "frere-jacques.txt");
	const Notes ref = realNotes(src);
	std::cout << "Reference: " << ref.size() << " notes, BPM " << src.bpm << std::endl;
	check(ref.size() == 32, "reference note count");
	check(src.title == QString::fromUtf8("Frère Jacques"), "UTF-8 title");
	check(!ref.empty() && std::abs(ref.front().begin - 2.0) < 1e-6, "reference GAP");

	// Exact formats (tolerances: rounding to the format's time resolution)
	roundTrip("UltraStar TXT", src, [&](QString const& p) { UltraStarTXTWriter(src, p); }, "notes.txt",
	  Tolerance{ 0.001, true, true, true });
	roundTrip("SingStar XML", src, [&](QString const& p) { SingStarXMLWriter(src, p); }, "notes.xml",
	  Tolerance{ 0.08, true, true, true });
	roundTrip("Frets on Fire MIDI", src, [&](QString const& p) { FoFMIDIWriter(src, p); }, "song.ini",
	  Tolerance{ 0.01, true, false, true });
	roundTrip("Enhanced LRC", src, [&](QString const& p) { LRCWriter(src, p, true); }, "song.lrc",
	  Tolerance{ 0.006, false, true, true });
	roundTrip("Soramimi TXT", src, [&](QString const& p) { SMMWriter(src, p); },
	  src.artist + " - " + src.title + ".txt", Tolerance{ 0.006, false, true, true });

	// Plain LRC only keeps one timestamp per phrase: compare the phrases
	{
		std::cout << "- LRC" << std::endl;
		QTemporaryDir dir;
		LRCWriter(src, dir.path(), false);
		Song parsed(dir.path() + "/", "song.lrc");
		const Notes got = realNotes(parsed);
		std::size_t i = 0, j = 0, phrases = 0;
		while (i < ref.size() && j < got.size()) {
			const double begin = ref[i].begin;
			const QString a = phraseText(ref, i), b = phraseText(got, j);
			check(a == b, QString("LRC phrase %1: '%2' != '%3'").arg(phrases).arg(b, a));
			check(std::abs(got[j - 1].begin - begin) < 0.006, QString("LRC phrase %1 start").arg(phrases));
			++phrases;
		}
		check(phrases == 8 && i == ref.size() && j == got.size(), QString("LRC phrase count %1").arg(phrases));
		// A plain LRC line must start at its own timestamp and end before the next line
		for (std::size_t k = 1; k < got.size(); ++k)
			check(got[k - 1].end <= got[k].begin + 1e-9, QString("LRC line %1 overlaps the next one").arg(k - 1));
	}

	// Hand written plain LRC
	{
		std::cout << "- LRC import" << std::endl;
		Song lrc(data, "plain.lrc");
		const Notes got = realNotes(lrc);
		check(got.size() == 3, QString("plain LRC lines: %1").arg(got.size()));
		if (got.size() == 3) {
			check(std::abs(got[0].begin - 2.0) < 1e-6 && std::abs(got[0].end - 6.8) < 1e-6, "plain LRC line 1 timing");
			check(std::abs(got[1].begin - 6.8) < 1e-6 && std::abs(got[1].end - 11.6) < 1e-6, "plain LRC line 2 timing");
			check(std::abs(got[2].begin - 11.6) < 1e-6, "plain LRC line 3 start");
		}
		check(lrc.title == QString::fromUtf8("Frère Jacques") && lrc.artist == "Traditional", "plain LRC tags");
	}

	// Hand written Soramimi with a gap between syllables
	{
		std::cout << "- Soramimi import" << std::endl;
		Song smm(data, "soramimi.txt");
		const Notes got = realNotes(smm);
		check(got.size() == 6, QString("Soramimi notes: %1").arg(got.size()));
		if (got.size() == 6) {
			check(got[1].syllable == "re " && std::abs(got[1].begin - 2.6) < 1e-6 && std::abs(got[1].end - 3.2) < 1e-6, "Soramimi syllable timing");
			check(std::abs(got[4].end - 5.5) < 1e-6 && std::abs(got[5].begin - 6.0) < 1e-6, "Soramimi gap");
			check(got[4].lineBreak && !got[5].lineBreak, "Soramimi phrases");
		}
	}

	// Encoding detection
	{
		std::cout << "- Encodings" << std::endl;
		const QString e = QString::fromUtf8("Frère € ’");
		check(TextCodecSelector::decode(e.toUtf8()) == e, "UTF-8");
		check(TextCodecSelector::decode(QByteArray("\xEF\xBB\xBF", 3) + e.toUtf8()) == e, "UTF-8 with BOM");
		check(TextCodecSelector::decode(QByteArray("Fr\xE8re \x80 \x92", 9)) == e, "Windows-1252 fallback");
	}

	std::cout << g_checks - g_failures << "/" << g_checks << " checks passed" << std::endl;
	return g_failures ? 1 : 0;
}
