#pragma once

#include <QByteArray>
#include <QFile>
#include <QString>
#include <QStringDecoder>

/**
 * @brief Text decoding for song and lyrics files of unknown encoding.
 *
 * Song files in the wild are mostly UTF-8 (with or without BOM), sometimes UTF-16
 * (with BOM) and, for older UltraStar files, Windows-1252 / Latin-1. We detect the
 * BOM, then validate UTF-8 and finally fall back to Windows-1252, which is a
 * superset of the printable Latin-1 range.
 */
struct TextCodecSelector {
	/// Decode Windows-1252 (Latin-1 with the 0x80-0x9F printable extensions)
	static QString fromWindows1252(QByteArray const& ba) {
		static const char16_t cp1252[32] = {
			0x20AC, 0xFFFD, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
			0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0xFFFD, 0x017D, 0xFFFD,
			0xFFFD, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
			0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0xFFFD, 0x017E, 0x0178 };
		QString out;
		out.reserve(ba.size());
		for (char c: ba) {
			unsigned char u = static_cast<unsigned char>(c);
			out.append(u >= 0x80 && u < 0xA0 ? QChar(cp1252[u - 0x80]) : QChar(u));
		}
		return out;
	}

	/// Decode a byte array, guessing its encoding
	static QString decode(QByteArray const& ba) {
		if (ba.isEmpty()) return QString();
		// A BOM tells us everything (UTF-8/16/32)
		if (auto enc = QStringConverter::encodingForData(ba)) {
			QStringDecoder decoder(*enc); // Initial BOM is skipped by default
			return decoder(ba);
		}
		// Strict UTF-8 validation
		{
			QStringDecoder decoder(QStringConverter::Utf8, QStringConverter::Flag::Stateless);
			QString data = decoder(ba);
			if (!decoder.hasError()) return data;
		}
		return fromWindows1252(ba);
	}

	static QString readAllAndHandleEncoding(QFile &file, QObject* /*parent*/ = nullptr) {
		return decode(file.readAll());
	}
};
