#include "PG_DisaDataTableModel.h"

#include <Resources/PG_ResourceManager.h>
#include <Stream/PG_StreamInByteFile.h>
#include <Disa/fileformats/PG_ShiftJisEncoder.h>
#include <Util/PG_StringUtil.h>
#include <Util/PG_Utf8.h>
#include <Util/Debug/PG_DebugOut.h>

#include <cstdint>
#include <Disa/fileformats/PG_Utf8ToShiftJisLookUpTable.h>

#include <charconv>
#include <cstring>
#include <fstream>
#include <iterator>

using namespace PG_DefDefinition;

namespace {
	constexpr std::size_t g_maxRows = 9000;

	struct ByteReader {
		const std::vector<char>& data;
		std::size_t pos = 0;

		bool read(void* out, std::size_t bytes) {
			if (pos + bytes > data.size()) return false;
			std::memcpy(out, data.data() + pos, bytes);
			pos += bytes;
			return true;
		}
		bool read(std::string& out, std::size_t bytes) {
			if (pos + bytes > data.size()) return false;
			out.assign(data.data() + pos, bytes);
			pos += bytes;
			return true;
		}
	};

	/// Byte size of a number, the definition files also allow the size in bits
	std::size_t numberByteSize(const RowFormat& format) {
		switch (format.byteSize) {
		case 2: case 16: return 2;
		case 4: case 32: return 4;
		case 8: case 64: return 8;
		default: return 1;
		}
	}

	bool isShiftJisLeadByte(unsigned char c) {
		return (c >= 0x81 && c <= 0x9F) || (c >= 0xE0 && c <= 0xFC);
	}

	/**
	* @brief Converts to full width Shift JIS, like the game files use.
	* @details utf8ToShiftJis packs the utf8 bytes of a char in reverse order of its lookup table, so every
	* none ASCII char misses and is looked up here again with the bytes swapped.
	*/
	std::string toShiftJis(const std::string& utf8) {
		return utf8ToShiftJis(utf8, true, [](uint32_t packed) -> unsigned short {
			uint32_t swapped = 0;
			for (; packed; packed >>= 8) swapped = (swapped << 8) | (packed & 0xFF);
			return utf8ToShiftJis(swapped);
		});
	}

	/// Cuts the string to at most maxBytes, without splitting a double byte char
	void clampShiftJis(std::string& sjis, std::size_t maxBytes) {
		std::size_t i = 0;
		while (i < sjis.size()) {
			const std::size_t charSize = isShiftJisLeadByte(sjis[i]) ? 2 : 1;
			if (i + charSize > maxBytes) break;
			i += charSize;
		}
		sjis.resize(std::min(i, sjis.size()));
	}

	std::string utf16ToUtf8(const std::string& utf16) {
		std::string out;
		for (std::size_t i = 0; i + 1 < utf16.size(); i += 2) {
			char32_t c = (unsigned char)utf16[i] | ((unsigned char)utf16[i + 1] << 8);
			if (c >= 0xD800 && c <= 0xDBFF && i + 3 < utf16.size()) {
				const char32_t low = (unsigned char)utf16[i + 2] | ((unsigned char)utf16[i + 3] << 8);
				if (low >= 0xDC00 && low <= 0xDFFF) {
					c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
					i += 2;
				}
			}
			PG_Utf8::append(out, c); //a lone surrogate becomes U+FFFD
		}
		return out;
	}

	std::string utf8ToUtf16(const std::string& utf8) {
		std::string out;
		const auto push = [&out](char32_t c) {
			out.push_back(char(c & 0xFF));
			out.push_back(char((c >> 8) & 0xFF));
		};
		for (std::size_t i = 0; i < utf8.size();) {
			char32_t code = PG_Utf8::decode(utf8, i);
			if (code >= 0x10000) {
				code -= 0x10000;
				push(0xD800 + (code >> 10));
				push(0xDC00 + (code & 0x3FF));
			}
			else push(code);
		}
		return out;
	}

	/// Reads the length prefix of a dynamic string or returns the fixed size
	bool readStringSize(const RowFormat& format, ByteReader& reader, std::size_t& sizeOut) {
		if (format.dynamicLength == 0) {
			sizeOut = format.byteSize;
			return true;
		}
		uint64_t size = 0;
		if (format.dynamicLength > sizeof(size) || !reader.read(&size, format.dynamicLength)) return false;
		sizeOut = size;
		return true;
	}

	/**
	* @returns false when the data ended too early
	* @param rawOut Gets the bytes of a text cell as they are in the file
	*/
	bool readCell(const RowFormat& format, ByteReader& reader, std::string& out, std::optional<std::string>* rawOut = nullptr) {
		switch (format.type) {
		case RowFormat::ZERO: {
			std::string skip;
			if (!reader.read(skip, format.byteSize)) return false;
			if (rawOut) *rawOut = std::move(skip);
			return true;
		}
		case RowFormat::INT:
		case RowFormat::UINT: {
			const std::size_t bytes = numberByteSize(format);
			uint64_t raw = 0;
			if (!reader.read(&raw, bytes)) return false;
			if (format.type == RowFormat::INT && bytes < 8 && (raw >> (bytes * 8 - 1)) & 1) {
				raw |= ~uint64_t(0) << (bytes * 8); //sign extend
			}
			out = format.type == RowFormat::INT ? std::to_string(int64_t(raw)) : std::to_string(raw);
			return true;
		}
		case RowFormat::SHIFT_JIS: {
			std::size_t size = 0;
			std::string sjis;
			if (!readStringSize(format, reader, size) || !reader.read(sjis, size)) return false;
			if (rawOut) *rawOut = sjis;
			if (format.dynamicLength == 0) sjis.resize(std::strlen(sjis.c_str()));
			out = shiftJisToUtf8(sjis);
			return true;
		}
		case RowFormat::UNICODE: {
			std::size_t size = 0;
			std::string utf16;
			if (!readStringSize(format, reader, size) || !reader.read(utf16, size)) return false;
			if (rawOut) *rawOut = utf16;
			if (format.dynamicLength == 0) {
				std::size_t end = 0;
				while (end + 1 < utf16.size() && (utf16[end] != 0 || utf16[end + 1] != 0)) end += 2;
				utf16.resize(end);
			}
			out = utf16ToUtf8(utf16);
			return true;
		}
		case RowFormat::HEX: {
			std::size_t size = 0;
			std::string bytes;
			if (!readStringSize(format, reader, size) || !reader.read(bytes, size)) return false;
			out = PG_StringUtil::toHex(bytes); //upper case, like toHexSanitized gives it
			return true;
		}
		default: return false;
		}
	}

	void writeNumber(std::vector<char>& out, uint64_t value, std::size_t bytes) {
		for (std::size_t i = 0; i < bytes; ++i) out.push_back(char((value >> (i * 8)) & 0xFF));
	}

	void writeString(const RowFormat& format, std::vector<char>& out, std::string bytes) {
		if (format.dynamicLength > 0) {
			writeNumber(out, bytes.size(), format.dynamicLength);
			out.insert(out.end(), bytes.begin(), bytes.end());
			return;
		}
		bytes.resize(format.byteSize, 0);
		out.insert(out.end(), bytes.begin(), bytes.end());
	}

	void writeCell(const RowFormat& format, std::vector<char>& out, const std::string& value) {
		switch (format.type) {
		case RowFormat::ZERO: out.insert(out.end(), format.byteSize, 0); break;
		case RowFormat::INT: {
			int64_t number = 0;
			std::from_chars(value.data(), value.data() + value.size(), number);
			writeNumber(out, uint64_t(number), numberByteSize(format));
		}break;
		case RowFormat::UINT: {
			uint64_t number = 0;
			std::from_chars(value.data(), value.data() + value.size(), number);
			writeNumber(out, number, numberByteSize(format));
		}break;
		case RowFormat::SHIFT_JIS: {
			std::string sjis = toShiftJis(value);
			if (format.dynamicLength == 0) clampShiftJis(sjis, format.byteSize);
			writeString(format, out, std::move(sjis));
		}break;
		case RowFormat::UNICODE: {
			std::string utf16 = utf8ToUtf16(value);
			if (format.dynamicLength == 0 && utf16.size() > format.byteSize) utf16.resize(format.byteSize & ~1u);
			writeString(format, out, std::move(utf16));
		}break;
		case RowFormat::HEX: {
			//the text was sanitized by validate, so it is plain hex digits
			std::string bytes;
			if (auto data = PG_StringUtil::hexToData(value)) bytes.assign(data->begin(), data->end());
			writeString(format, out, std::move(bytes));
		}break;
		default: break;
		}
	}

	std::string csvEscape(const std::string& value) {
		if (value.find_first_of(",\"\n\r") == std::string::npos) return value;
		std::string out = "\"";
		for (char c : value) {
			if (c == '"') out.push_back('"');
			out.push_back(c);
		}
		out.push_back('"');
		return out;
	}

	/// Spreadsheets in some locales use ';' or tabs, the one used most in the first line outside of quotes wins
	char detectCsvSeparator(const std::string& text) {
		std::size_t commas = 0, semicolons = 0, tabs = 0;
		bool inQuotes = false;
		for (char c : text) {
			if (c == '"') inQuotes = !inQuotes;
			else if (inQuotes) continue;
			else if (c == '\n' || c == '\r') break;
			else if (c == ',') ++commas;
			else if (c == ';') ++semicolons;
			else if (c == '\t') ++tabs;
		}
		if (semicolons > commas && semicolons >= tabs) return ';';
		if (tabs > commas && tabs > semicolons) return '\t';
		return ',';
	}

	/// RFC 4180, quoted fields may hold separators, quotes as "" and line breaks. Empty lines are skipped.
	std::vector<std::vector<std::string>> parseCsv(const std::string& text, char separator) {
		std::vector<std::vector<std::string>> rows;
		std::vector<std::string> row;
		std::string field;
		bool inQuotes = false;
		bool lineHasContent = false;

		const auto endLine = [&] {
			if (lineHasContent) {
				row.push_back(std::move(field));
				rows.push_back(std::move(row));
			}
			row.clear();
			field.clear();
			lineHasContent = false;
		};

		for (std::size_t i = 0; i < text.size(); ++i) {
			const char c = text[i];
			if (inQuotes) {
				if (c != '"') field.push_back(c);
				else if (i + 1 < text.size() && text[i + 1] == '"') {
					field.push_back('"');
					++i;
				}
				else inQuotes = false;
				continue;
			}

			if (c == '"') {
				inQuotes = true;
				lineHasContent = true;
			}
			else if (c == separator) {
				row.push_back(std::move(field));
				field.clear();
				lineHasContent = true;
			}
			else if (c == '\r' || c == '\n') {
				if (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n') ++i;
				endLine();
			}
			else {
				field.push_back(c);
				lineHasContent = true;
			}
		}
		endLine();
		return rows;
	}

	std::string formatTypeName(const RowFormat& format) {
		switch (format.type) {
		case RowFormat::INT: return "a signed " + std::to_string(numberByteSize(format) * 8) + " bit number";
		case RowFormat::UINT: return "an unsigned " + std::to_string(numberByteSize(format) * 8) + " bit number";
		case RowFormat::HEX: return "hex bytes";
		default: return "text";
		}
	}
}

PG_Dir PG_DisaDataTableModel::getDefDir() {
	return PG_Dir(PG_ResourceManager::resourceLocation().getDir() + "/script/disa/defFiles");
}

PG_File PG_DisaDataTableModel::findDefFile(const PG_File& dataFile) {
	std::string dataName = dataFile.getName();
	PG_StringUtil::toUpper(dataName);

	PG_File found;
	std::size_t foundLength = 0;
	for (const PG_File& defFile : getDefDir().files()) {
		if (!PG_StringUtil::isEqualCaseless(defFile.getFileExtension(), "DEF")) continue;
		std::string defName = defFile.getName();
		PG_StringUtil::toUpper(defName);
		if (defName.size() > foundLength && dataName.starts_with(defName)) {
			found = defFile;
			foundLength = defName.size();
		}
	}
	return found;
}

std::expected<void, std::string> PG_DisaDataTableModel::open(const PG_File& file) {
	const PG_File defFile = findDefFile(file);
	if (defFile.isEmpty()) {
		return std::unexpected("There is no definition for \"" + file.getFile() + "\". The file name must start with the name of a definition in \""
			+ getDefDir().getDir() + "\"!");
	}

	PG_Def def;
	{
		PG::STREAM::InByteFile defReader(defFile);
		if (!defReader.isOpen()) {
			return std::unexpected("Failed to open definition \"" + defFile.getPath() + "\"!");
		}
		try {
			def = PG_Def::parse(&defReader);
		}
		catch (const std::exception& e) {
			return std::unexpected("Failed to parse definition \"" + defFile.getFile() + "\": " + e.what());
		}
	}
	if (def.header.empty() || def.formats.empty()) {
		return std::unexpected("The definition \"" + defFile.getFile() + "\" has no columns or no row format!");
	}

	std::vector<char> data;
	{
		std::ifstream stream(file.getPath(), std::ios::binary);
		if (!stream) {
			return std::unexpected("Failed to open \"" + file.getPath() + "\"!");
		}
		data.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
	}

	ByteReader reader{ data };
	std::vector<std::string> headerValues;
	std::size_t rowCount = 0;
	bool hasRowCount = false;
	for (const HeaderFormat& format : def.headerFormats) {
		std::string value;
		if (!readCell(format.format, reader, value)) {
			return std::unexpected("The file is too small for the header of \"" + defFile.getFile() + "\"!");
		}
		if (format.headerType == HeaderFormat::ROW_SIZE && format.format.type != RowFormat::ZERO) {
			const std::size_t count = std::stoull(value);
			if (hasRowCount && count != rowCount) {
				return std::unexpected("The row counters in the header don't match (" + std::to_string(rowCount) + " != " + value + ")!");
			}
			rowCount = count;
			hasRowCount = true;
		}
		headerValues.push_back(std::move(value));
	}

	if (rowCount > g_maxRows) {
		return std::unexpected("The file claims to have " + std::to_string(rowCount) + " rows, that is too many! Is it the right definition?");
	}

	std::vector<Row> rows(rowCount);
	for (Row& row : rows) {
		for (const RowFormat& format : def.formats) {
			Cell& cell = row.emplace_back();
			if (!readCell(format, reader, cell.text, &cell.raw)) {
				return std::unexpected("The file ended before all " + std::to_string(rowCount) + " rows were read! Is it the right definition?");
			}
		}
	}

	//the column header[a] shows the a-th none zero format
	for (std::size_t i = 0, a = 0; i < def.formats.size() && a < def.header.size(); ++i) {
		if (def.formats[i].type == RowFormat::ZERO) continue;
		def.header[a++].formatIndex = int(i);
	}

	if (!m_rows.empty()) {
		const std::size_t oldSize = m_rows.size();
		m_rows.clear();
		emit itemsRemoved(0, oldSize - 1);
	}
	m_def = std::move(def);
	m_headerValues = std::move(headerValues);
	m_trailingData.assign(data.begin() + reader.pos, data.end());
	m_rows = std::move(rows);
	m_file = file;
	m_modified = false;

	if (!m_rows.empty()) emit itemsAdded(0, m_rows.size() - 1);
	emit sizeChanged();
	emit fileChanged();
	emit modifiedChanged();
	return {};
}

bool PG_DisaDataTableModel::save(const PG_File& file) {
	if (!isOpen() || file.isEmpty()) return false;

	std::vector<char> data;
	for (std::size_t i = 0; i < m_def.headerFormats.size(); ++i) {
		const HeaderFormat& format = m_def.headerFormats[i];
		const bool isRowSize = format.headerType == HeaderFormat::ROW_SIZE && format.format.type != RowFormat::ZERO;
		writeCell(format.format, data, isRowSize ? std::to_string(m_rows.size()) : m_headerValues[i]);
	}

	for (const Row& row : m_rows) {
		for (std::size_t i = 0; i < m_def.formats.size(); ++i) {
			const RowFormat& format = m_def.formats[i];
			if (row[i].raw) writeString(format, data, *row[i].raw);
			else writeCell(format, data, row[i].text);
		}
	}

	data.insert(data.end(), m_trailingData.begin(), m_trailingData.end());

	std::ofstream stream(file.getPath(), std::ios::binary | std::ios::trunc);
	if (!stream) return false;
	stream.write(data.data(), data.size());
	if (!stream) return false;

	m_file = file;
	setModified(false);
	emit fileChanged();
	return true;
}

bool PG_DisaDataTableModel::exportCSV(const PG_File& file) const {
	if (!isOpen() || file.isEmpty()) return false;
	std::ofstream stream(file.getPath(), std::ios::binary | std::ios::trunc);
	if (!stream) return false;

	for (std::size_t c = 0; c < getColumnCount(); ++c) {
		if (c) stream << ',';
		stream << csvEscape(getColumnName(c));
	}
	stream << '\n';
	for (std::size_t r = 0; r < m_rows.size(); ++r) {
		for (std::size_t c = 0; c < getColumnCount(); ++c) {
			if (c) stream << ',';
			if (const Cell* cell = getCell(r, c)) stream << csvEscape(cell->text);
		}
		stream << '\n';
	}
	return bool(stream);
}

std::expected<std::string, std::string> PG_DisaDataTableModel::importCSV(const PG_File& file) {
	if (!isOpen()) return std::unexpected("No file is open!");
	if (file.isEmpty()) return std::unexpected("No file was given!");

	std::string text;
	{
		std::ifstream stream(file.getPath(), std::ios::binary);
		if (!stream) {
			return std::unexpected("Failed to open \"" + file.getPath() + "\"!");
		}
		text.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
	}
	if (text.starts_with("\xEF\xBB\xBF")) text.erase(0, 3);
	if (!PG_Utf8::isValid(text)) {
		return std::unexpected("\"" + file.getFile() + "\" is not UTF-8 encoded! Please save it as \"CSV UTF-8\".");
	}

	const auto csv = parseCsv(text, detectCsvSeparator(text));
	if (csv.empty()) {
		return std::unexpected("\"" + file.getFile() + "\" is empty!");
	}

	//table column -> csv column, or -1 when it isn't imported
	const std::vector<std::string>& csvHeader = csv.front();
	std::vector<int> csvColumnOf(getColumnCount(), -1);
	std::vector<bool> csvColumnUsed(csvHeader.size(), false);
	std::vector<std::string> skippedNoEdit;
	std::size_t importedColumns = 0;
	for (std::size_t c = 0; c < getColumnCount(); ++c) {
		const std::string name = getColumnName(c);
		for (std::size_t i = 0; i < csvHeader.size(); ++i) {
			std::string csvName = csvHeader[i];
			PG_StringUtil::trim(csvName);
			if (csvColumnUsed[i] || !PG_StringUtil::isEqualCaseless(csvName, name)) continue;
			csvColumnUsed[i] = true;
			if (isEditable(c)) {
				csvColumnOf[c] = int(i);
				++importedColumns;
			}
			else skippedNoEdit.push_back(name);
			break;
		}
	}
	if (importedColumns == 0) {
		return std::unexpected("None of the CSV columns match an editable column of the table! The first line must hold the column names.");
	}

	const std::size_t rowCount = csv.size() - 1;
	if (rowCount > g_maxRows) {
		return std::unexpected("The CSV has " + std::to_string(rowCount) + " rows, at most " + std::to_string(g_maxRows) + " are allowed!");
	}

	std::vector<Row> rows;
	rows.reserve(rowCount);
	for (std::size_t r = 0; r < rowCount; ++r) {
		const std::vector<std::string>& csvRow = csv[r + 1];
		const bool isNew = r >= m_rows.size();
		Row& row = rows.emplace_back(isNew ? makeDefaultRow() : m_rows[r]);

		for (std::size_t c = 0; c < getColumnCount(); ++c) {
			if (!getFormat(c)) continue;
			Cell& cell = row[m_def.header[c].formatIndex];
			const int csvColumn = csvColumnOf[c];

			//new rows continue the counting of index columns that are not imported
			if (isNew && r > 0 && m_def.header[c].type == ColumnFormat::INDEX && (csvColumn < 0 || std::size_t(csvColumn) >= csvRow.size())) {
				const std::string& previous = rows[r - 1][m_def.header[c].formatIndex].text;
				long long value = 0;
				std::from_chars(previous.data(), previous.data() + previous.size(), value);
				std::string next = std::to_string(value + 1);
				if (validate(*getFormat(c), next)) cell.text = std::move(next);
				continue;
			}
			if (csvColumn < 0 || std::size_t(csvColumn) >= csvRow.size()) continue;

			const RowFormat& format = *getFormat(c);
			std::string value = csvRow[csvColumn];
			PG_StringUtil::trim(value);
			//an empty number is treated like a missing value
			if (value.empty() && (format.type == RowFormat::INT || format.type == RowFormat::UINT)) continue;
			if (!validate(format, value)) {
				return std::unexpected("Row " + std::to_string(r + 1) + ", column \"" + getColumnName(c) + "\": \"" + csvRow[csvColumn]
					+ "\" is not valid, it must be " + formatTypeName(format) + "!");
			}
			if (value != cell.text) {
				cell.text = std::move(value);
				cell.raw.reset();
			}
		}
	}

	std::vector<std::string> ignored;
	for (std::size_t i = 0; i < csvHeader.size(); ++i) {
		if (!csvColumnUsed[i]) ignored.push_back(csvHeader[i]);
	}

	if (!m_rows.empty()) {
		const std::size_t oldSize = m_rows.size();
		m_rows.clear();
		emit itemsRemoved(0, oldSize - 1);
	}
	m_rows = std::move(rows);
	if (!m_rows.empty()) emit itemsAdded(0, m_rows.size() - 1);
	emit sizeChanged();
	setModified(true);

	const auto join = [](const std::vector<std::string>& names) {
		std::string out;
		for (const std::string& name : names) out += (out.empty() ? "\"" : ", \"") + name + "\"";
		return out;
	};
	std::string summary = "Imported " + std::to_string(importedColumns) + " of " + std::to_string(getColumnCount()) + " columns into "
		+ std::to_string(m_rows.size()) + " rows.";
	if (!skippedNoEdit.empty()) summary += "\nNot editable, so skipped: " + join(skippedNoEdit);
	if (!ignored.empty()) summary += "\nUnknown CSV columns: " + join(ignored);
	return summary;
}

std::string PG_DisaDataTableModel::getColumnName(std::size_t column) const {
	if (column >= m_def.header.size()) return {};
	std::string name = m_def.header[column].name;
	//PG_Def marks names that start with '$' with 0x80, so they don't collide with column ranges
	if (!name.empty() && (unsigned char)name.front() == 0x80) name.front() = '$';
	return name;
}

float PG_DisaDataTableModel::getColumnWidth(std::size_t column) const {
	constexpr float charWidth = 10.5f; //roughly, at the font size of the table
	const float nameWidth = getColumnName(column).size() * charWidth + 20.f;
	const RowFormat* format = getFormat(column);
	if (!format) return nameWidth;

	float dataWidth = 60.f;
	switch (format->type) {
	case RowFormat::SHIFT_JIS:
	case RowFormat::UNICODE:
		dataWidth = format->dynamicLength ? 300.f : glm::clamp(format->byteSize * 7.f, 80.f, 600.f);
		break;
	case RowFormat::HEX:
		dataWidth = format->dynamicLength ? 300.f : glm::clamp(format->byteSize * 2.f * charWidth, 60.f, 600.f);
		break;
	case RowFormat::INT:
	case RowFormat::UINT:
		dataWidth = numberByteSize(*format) >= 4 ? 110.f : 60.f;
		break;
	default: break;
	}
	return std::max(nameWidth, dataWidth);
}

void PG_DisaDataTableModel::insertRow(std::size_t at) {
	if (!isOpen() || m_rows.size() >= g_maxRows) return;
	at = std::min(at, m_rows.size());

	Row row = m_rows.empty() ? makeDefaultRow() : m_rows[std::min(at, m_rows.size() - 1)];

	m_rows.insert(m_rows.begin() + at, std::move(row));
	emit itemsAdded(at, at);
	if (at + 1 < m_rows.size()) {
		shiftIndexColumns(at + 1, 1);
		emit itemsChanged(at + 1, m_rows.size() - 1, { PG_Identity_Location, PG_Identity_Text });
	}
	emit sizeChanged();
	setModified(true);
}

void PG_DisaDataTableModel::removeRow(std::size_t at) {
	if (at >= m_rows.size()) return;
	m_rows.erase(m_rows.begin() + at);
	emit itemsRemoved(at, at);
	if (at < m_rows.size()) {
		shiftIndexColumns(at, -1);
		emit itemsChanged(at, m_rows.size() - 1, { PG_Identity_Location, PG_Identity_Text });
	}
	emit sizeChanged();
	setModified(true);
}

void PG_DisaDataTableModel::moveRow(std::size_t from, std::size_t to) {
	if (from >= m_rows.size() || to >= m_rows.size() || from == to) return;
	std::swap(m_rows[from], m_rows[to]);
	for (std::size_t c = 0; c < m_def.header.size(); ++c) {
		Cell* fromCell = getCell(from, c);
		Cell* toCell = getCell(to, c);
		if (m_def.header[c].type == ColumnFormat::INDEX && fromCell && toCell) std::swap(*fromCell, *toCell);
	}
	emit itemsChanged(std::min(from, to), std::max(from, to), { PG_Identity_Item, PG_Identity_Text });
	setModified(true);
}

std::size_t PG_DisaDataTableModel::sizeOfDimension(std::size_t dim) const {
	switch (dim) {
	case 0: return m_rows.size();
	case 1: return m_def.header.size();
	default: return 0;
	}
}

bool PG_DisaDataTableModel::isIndexValid(const PG_Index& index) const {
	if (index.size() == 0 || index.size() > 2) return false;
	const auto row = index.get(0);
	if (row < 0 || row >= int(m_rows.size())) return false;
	if (index.size() == 1) return true;
	const auto column = index.get(1);
	return column >= 0 && column < int(m_def.header.size());
}

PG_Variety PG_DisaDataTableModel::getData(PG_Index index, Identity identity) const {
	if (!isIndexValid(index)) return PG_Variety();
	const std::size_t row = index.get(0);
	const std::size_t column = index.size() < 2 ? 0 : index.get(1);

	switch (identity) {
	case PG_Identity_Location: return PG_Variety(getLocation(index));
	case PG_Identity_Text:
	case PG_Identity_Edit:
	{
		const Cell* cell = getCell(row, column);
		return PG_Variety(cell ? cell->text : std::string());
	}
	case PG_Identity_Tooltip: return PG_Variety(getColumnName(column));
	case Identity_Editable: return PG_Variety(isEditable(column));
	case Identity_Background: return PG_Variety(getBackground(row, column));
	default: return PG_Variety();
	}
}

void PG_DisaDataTableModel::setData(PG_Index index, const PG_Variety& data, Identity identity) {
	if (identity != PG_Identity_Text && identity != PG_Identity_Edit) return;
	if (!isIndexValid(index)) return;
	const std::size_t row = index.get(0);
	const std::size_t column = index.size() < 2 ? 0: index.get(1);
	Cell* cell = getCell(row, column);
	if (!isEditable(column) || !cell) return;

	std::string value = data.convert<std::string>();
	PG_StringUtil::trim(value);
	const bool valid = validate(*getFormat(column), value);
	if (valid && value != cell->text) {
		cell->text = std::move(value);
		cell->raw.reset();
		setModified(true);
	}
	//also when rejected, so the view shows the old value again
	emit itemsChanged(row, row, { PG_Identity_Text });
}

PG_DisaDataTableModel::Row PG_DisaDataTableModel::makeDefaultRow() const {
	Row row;
	for (const RowFormat& format : m_def.formats) {
		row.push_back(Cell{ format.type == RowFormat::INT || format.type == RowFormat::UINT ? "0" : "" });
	}
	return row;
}

const RowFormat* PG_DisaDataTableModel::getFormat(std::size_t column) const {
	if (column >= m_def.header.size()) return nullptr;
	const int formatIndex = m_def.header[column].formatIndex;
	if (formatIndex < 0 || formatIndex >= int(m_def.formats.size())) return nullptr;
	return &m_def.formats[formatIndex];
}

const PG_DisaDataTableModel::Cell* PG_DisaDataTableModel::getCell(std::size_t row, std::size_t column) const {
	if (row >= m_rows.size() || !getFormat(column)) return nullptr;
	return &m_rows[row][m_def.header[column].formatIndex];
}

PG_DisaDataTableModel::Cell* PG_DisaDataTableModel::getCell(std::size_t row, std::size_t column) {
	return const_cast<Cell*>(std::as_const(*this).getCell(row, column));
}

bool PG_DisaDataTableModel::isEditable(std::size_t column) const {
	return getFormat(column) && m_def.header[column].flag != ColumnFormat::NOEDIT;
}

glm::vec4 PG_DisaDataTableModel::getBackground(std::size_t row, std::size_t column) const {
	const ColumnFormat& col = m_def.header[column];
	const RowFormat* format = getFormat(column);
	if (!col.hasColor || !format || (format->type != RowFormat::INT && format->type != RowFormat::UINT)) return glm::vec4(0.f);

	constexpr float alpha = 0.35f; //the colors are meant for a white table, toned down for the dark one
	const glm::vec3 minColor = glm::vec3(col.colorMinBackground) / 255.f;
	const glm::vec3 maxColor = glm::vec3(col.colorMaxBackground) / 255.f;
	if (col.colorMin == col.colorMax) return glm::vec4(minColor, alpha);

	long long value = 0;
	const std::string& text = getCell(row, column)->text;
	std::from_chars(text.data(), text.data() + text.size(), value);
	const float t = glm::clamp(float(value - col.colorMin) / float(col.colorMax - col.colorMin), 0.f, 1.f);
	return glm::vec4(glm::mix(minColor, maxColor, t), alpha);
}

bool PG_DisaDataTableModel::validate(const RowFormat& format, std::string& value) const {
	switch (format.type) {
	case RowFormat::INT: {
		long long number = 0;
		auto result = std::from_chars(value.data(), value.data() + value.size(), number);
		if (result.ec != std::errc() || result.ptr != value.data() + value.size()) return false;
		const std::size_t bits = numberByteSize(format) * 8;
		if (bits < 64) {
			const long long max = (1ll << (bits - 1)) - 1;
			if (number > max || number < -max - 1) return false;
		}
		value = std::to_string(number);
		return true;
	}
	case RowFormat::UINT: {
		unsigned long long number = 0;
		auto result = std::from_chars(value.data(), value.data() + value.size(), number);
		if (result.ec != std::errc() || result.ptr != value.data() + value.size()) return false;
		const std::size_t bits = numberByteSize(format) * 8;
		if (bits < 64 && number > (1ull << bits) - 1) return false;
		value = std::to_string(number);
		return true;
	}
	case RowFormat::SHIFT_JIS: {
		if (format.dynamicLength) return true;
		std::string sjis = toShiftJis(value);
		if (sjis.size() <= format.byteSize) return true;
		clampShiftJis(sjis, format.byteSize);
		value = shiftJisToUtf8(sjis);
		return true;
	}
	case RowFormat::UNICODE: {
		if (format.dynamicLength) return true;
		std::string utf16 = utf8ToUtf16(value);
		if (utf16.size() <= format.byteSize) return true;
		utf16.resize(format.byteSize & ~1u);
		value = utf16ToUtf8(utf16);
		return true;
	}
	case RowFormat::HEX: {
		//accepts spaces, 0x and commands like u2(258), so pasted hex works too
		auto hex = PG_StringUtil::toHexSanitized(value, true);
		if (!hex || (!format.dynamicLength && hex->size() / 2 > format.byteSize)) return false;
		value = std::move(*hex);
		return true;
	}
	default: return false;
	}
}

void PG_DisaDataTableModel::shiftIndexColumns(std::size_t startRow, long long amount) {
	for (std::size_t c = 0; c < m_def.header.size(); ++c) {
		if (m_def.header[c].type != ColumnFormat::INDEX) continue;
		for (std::size_t r = startRow; r < m_rows.size(); ++r) {
			Cell* cell = getCell(r, c);
			if (!cell) continue;
			long long value = 0;
			std::from_chars(cell->text.data(), cell->text.data() + cell->text.size(), value);
			cell->text = std::to_string(value + amount);
			cell->raw.reset();
		}
	}
}

void PG_DisaDataTableModel::setModified(bool modified) {
	if (m_modified == modified) return;
	m_modified = modified;
	emit modifiedChanged();
}
