#include "songparser.hh"
#include <stdexcept>
#include <QRegularExpression>
#include <QFileInfo>

// LRC has many variations: http://en.wikipedia.org/wiki/LRC_(file_format)
// We also support Soramimi format, which differs as follows:
//   * Per word timing, [] instead of <> (in contrast to "Enhanced LRC")
//   * Centisecond separator is ':' instead of '.'


bool SongParser::lrcCheck(QString const& data) {
	return data[0] == '[';
}

void SongParser::lrcParse() {
	VocalTrack vocal(TrackName::LEAD_VOCAL);
	Notes& notes = vocal.notes;
	QString line;

	while (getline(line)) {
		// LRC header tags
		if (line.startsWith("[ar:", Qt::CaseInsensitive)) {
			m_song.artist = line.mid(4).trimmed().remove(QRegularExpression("\\]$"));
		} else if (line.startsWith("[ti:", Qt::CaseInsensitive)) {
			m_song.title = line.mid(4).trimmed().remove(QRegularExpression("\\]$"));
		} else if (line.startsWith("[by:", Qt::CaseInsensitive)) {
			m_song.creator = line.mid(4).trimmed().remove(QRegularExpression("\\]$"));
		// TODO: Gap, [offset: ?
		} else if (line.length() >= 2 && line[1].isLetter()) {
			// Skip unknown header tags
			continue;
		} else { // Note parsing
			// These replacements are compatibility between Soramimi and "enhanced" LRC
			line.replace("<", "[").replace(">", "]");
			lrcNoteParse(line, vocal);
		}
	}

	// Soramimi files have no tags but are named "Artist - Title.txt"
	if (m_song.artist.isEmpty() && m_song.title.isEmpty()) {
		const QString base = QFileInfo(m_song.filename).completeBaseName();
		const int sep = base.indexOf(" - ");
		if (sep > 0) {
			m_song.artist = base.left(sep).trimmed();
			m_song.title = base.mid(sep + 3).trimmed();
		}
	}

	if (!notes.empty()) {
		vocal.beginTime = notes.front().begin;
		vocal.endTime = notes.back().end;
		// Insert notes
		m_song.insertVocalTrack(TrackName::LEAD_VOCAL, vocal);
	} else throw std::runtime_error(QT_TR_NOOP("Couldn't find any notes"));
}

bool SongParser::lrcNoteParse(QString line, VocalTrack& vocal) {
	if (line.isEmpty()) return false;
	if (line[0] != '[') throw std::runtime_error("Unexpected character at line start");

	Notes& notes = vocal.notes;
	bool parsingTime = true, createNote = false;
	QString timeStr = "", lyric = "";
	double time = 0, prevTime = 0;
	// Start traversing from 1 because we already know 0 is '['
	for (int i = 1; i < line.length(); ++i) {
		// Two state parser: either parsing timestamp or lyrics
		if (parsingTime) {
			if (line[i].toLatin1() == ']') { // Timestamp end
				parsingTime = false;
				prevTime = time;
				time = convertLRCTimestampToDouble(timeStr);
				timeStr.clear();
				if (!lyric.isEmpty()) {
					createNote = true;
				} else {
					// Clip the previous notes (and line end SLEEP) that run past this timestamp,
					// e.g. a plain LRC line whose end is only known from the next line
					for (auto it = notes.rbegin(); it != notes.rend() && it->end > time; ++it) {
						it->end = time;
						if (it->begin > time) it->begin = time;
					}
				}
			} else { // Accumulate timestamp string
				timeStr += line[i];
			}
		} else { // Lyrics parsing mode
			if (line[i].toLatin1() == '[') parsingTime = true; // Lyric end
			else lyric += line[i]; // Accumulate lyric string
		}

		// Create the note: a lyric closed by a timestamp spans [prevTime, time]
		if (createNote && !lyric.isEmpty()) {
			Note n(lyric);
			n.begin = prevTime;
			n.end = time;
			n.note = 33;
			notes.push_back(n);
			lyric.clear();
			createNote = false;
		}
	}
	// A trailing lyric without closing timestamp (plain LRC) starts at the last
	// timestamp; its end is unknown, it gets clipped by the next line's start.
	if (!lyric.isEmpty() && !lyric.trimmed().isEmpty()) {
		Note n(lyric);
		n.begin = time;
		n.end = time + 5.0;
		n.note = 33;
		notes.push_back(n);
		time = n.end;
	}

	// Add SLEEP to line end
	Note n;
	n.type = Note::SLEEP;
	n.begin = time;
	n.end = time;
	n.note = 33;
	notes.push_back(n);

	return true;
}

double SongParser::convertLRCTimestampToDouble(QString timeStamp) {
	bool ok = false;
	// This replacing is also LRC <-> Soramimi compatibility
	timeStamp.replace(QString(":"), QString("."));
	QString minutes = timeStamp.mid(0,2);
	QString seconds = timeStamp.mid(3,5);
	double min = minutes.toDouble(&ok);
	if (!ok) throw std::runtime_error("Invalid minutes in timestamp " + timeStamp.toStdString());
	double sec = seconds.toDouble(&ok);
	if (!ok) throw std::runtime_error("Invalid seconds in timestamp " + timeStamp.toStdString());
	return min * 60 + sec;
}
