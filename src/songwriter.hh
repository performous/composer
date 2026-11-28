#include "song.hh"
#include <QDir>
#include <fstream>

struct SongWriter
{
	SongWriter(const Song& s_, const QString& path_)
		: s(s_), path(path_) { QDir dir; dir.mkpath(path_); }
	const Song& s;
	QString path;
};

struct SingStarXMLWriter: public SongWriter
{
	SingStarXMLWriter(const Song& s_, const QString& path_)
		: SongWriter(s_, path_), tempo(s_.bpm > 0 ? s_.bpm : 180), res("Semiquaver") { writeXML(); }
private:
	void writeXML();
	int sec2dur(double sec) const;
	double dur2sec(int ts) const;
	int tempo;
	QString res;
};

struct UltraStarTXTWriter: public SongWriter
{
	UltraStarTXTWriter(const Song& s_, const QString& path_)
		: SongWriter(s_, path_), tempo(s_.bpm > 0 ? s_.bpm : 180), gap() { writeTXT(); }
private:
	void writeTXT();
	int sec2dur(double sec) const;
	double tempo;
	double gap; ///< Time of the first note in seconds (#GAP)
};

struct FoFMIDIWriter: public SongWriter
{
	FoFMIDIWriter(const Song& s_, const QString& path_)
		: SongWriter(s_, path_) {  writeINI(); writeMIDI(); }

private:
	void writeINI() const;
	void writeMIDI() const;
};

struct LRCWriter: public SongWriter
{
	LRCWriter(const Song& s_, const QString& path_, bool enhanced = false)
		: SongWriter(s_, path_) { writeLRC(enhanced); }
private:
	void writeLRC(bool enhancedLRC = false) const;
	QString sec2timestamp(double sec) const;
	QString EnhancedLRCsec2timestamp(double sec) const;
};

struct SMMWriter: public SongWriter
{
	SMMWriter(const Song& s_, const QString& path_)
		: SongWriter(s_,path_) { writeSMM(); }
private:
	void writeSMM() const;
	QString sec2timestamp(double sec) const;
};
