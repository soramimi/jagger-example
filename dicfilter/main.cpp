
#include <cstdio>
#include <sys/stat.h>
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>
#include <memory>
#include <vector>
#include <string_view>
#include <cstdint>
#include <unicode_conversion.h>

std::vector<std::string_view> split_lines(char const *begin, char const *end)
{
	std::vector<std::string_view> lines;
	char const *left = begin;
	char const *ptr = begin;
	while (1) {
		char const *last = ptr;
		int c = -1;
		if (ptr < end) {
			c = (unsigned char)*ptr++;
		}
		if (c == '\r' || c == '\n' || c < 0) {
			if (left < last) {
				lines.push_back(std::string_view(left, last - left));
			}
			if (c < 0) break;
			left = ptr;
		}
	}
	return lines;
}

std::vector<std::string_view> split_by_comma(char const *begin, char const *end)
{
	std::vector<std::string_view> words;
	char const *left = begin;
	char const *ptr = begin;
	while (1) {
		char const *last = ptr;
		int c = -1;
		if (ptr < end) {
			c = (unsigned char)*ptr++;
		}
		if (c == ',' || c < 0) {
			words.push_back(std::string_view(left, last - left));
			if (c < 0) break;
			left = ptr;
		}
	}
	return words;
}

enum DicField {
	DF_SURFACE = 0, // 表層形
	DF_LEFT_ID = 1, // 左文脈ID
	DF_RIGHT_ID = 2, // 右文脈ID
	DF_COST = 3, // コスト
	DF_POS = 4, // 品詞
	DF_POS1 = 5, // 品詞細分類1
	DF_POS2 = 6, // 品詞細分類2
	DF_POS3 = 7, // 品詞細分類3
	DF_BASE_FORM = 8, // 基本形
	DF_READING = 9, // 読み
	DF_NOTE = 10 // 備考
};

struct DicEntry {
	std::string surface;
	std::string left_id;
	std::string right_id;
	std::string cost;
	std::string pos;
	std::string pos1;
	std::string pos2;
	std::string pos3;
	std::string base_form;
	std::string reading;
	std::string note;
};

static inline bool is_hiragana(char16_t c)
{
	if (c == 0x30FC) return true;
	return c >= 0x3040 && c <= 0x309F;
}

static inline bool is_katakana(char16_t c)
{
	if (c == 0x30FC) return true;
	return c >= 0x30A0 && c <= 0x30FF;
}

static inline bool is_kanji(char16_t c)
{
	return (c >= 0x4E00 && c <= 0x9FAF) || (c >= 0x3400 && c <= 0x4DBF) || (c >= 0x20000 && c <= 0x2A6DF) || (c >= 0x2A700 && c <= 0x2B73F) || (c >= 0x2B740 && c <= 0x2B81F) || (c >= 0x2B820 && c <= 0x2CEAF);
}

bool is_all_katakana(std::u16string const &s)
{
	for (char16_t c : s) {
		if (!is_katakana(c)) return false;
	}
	return true;
}

bool is_rejected(std::u16string const &s)
{
	for (char16_t c : s) {
		if (is_hiragana(c) || is_katakana(c) || is_kanji(c)) continue;
		return true;
	}
	return false;
}

bool to_katakana(std::u16string *s)
{
	for (char16_t &c : *s) {
		if (is_katakana(c)) continue;
		if (is_hiragana(c)) {
			c += 0x60;
			continue;
		}
		return false;
	}
	return true;
}



int main()
{
	// char const *path = "../userdict";
	char const *path = "../jagger/model/kwdlc/dict";
	int fd = open(path, O_RDONLY);
	if (fd != -1) {
		struct stat st;
		if (fstat(fd, &st) != -1) {
			std::vector<char> buf(st.st_size);
			read(fd, buf.data(), st.st_size);
			if (!buf.empty()) {
				char const *begin = buf.data();
				char const *end = buf.data() + st.st_size;
				std::vector<std::string_view> lines = split_lines(begin, end);
				for (auto line : lines) {
					std::vector<std::string_view> words = split_by_comma(line.data(), line.data() + line.size());
					if (words.size() == 11) {
						// DicEntry entry {
						// 	.surface = words[DF_SURFACE],
						// 	.left_id = std::atoi(std::string(words[DF_LEFT_ID]).c_str()),
						// 	.right_id = std::atoi(std::string(words[DF_RIGHT_ID]).c_str()),
						// 	.cost = std::atoi(std::string(words[DF_COST]).c_str()),
						// 	.pos = words[DF_POS],
						// 	.pos1 = words[DF_POS1],
						// 	.pos2 = words[DF_POS2],
						// 	.pos3 = words[DF_POS3],
						// 	.base_form = words[DF_BASE_FORM],
						// 	.reading = words[DF_READING],
						// 	.note = words[DF_NOTE]
						// };
						// printf("%.*s,%d,%d,%d,%.*s,%.*s,%.*s,%.*s,%.*s,%.*s,%.*s\n",
						// 	(int)entry.surface.size(), entry.surface.data(),
						// 	entry.left_id,
						// 	entry.right_id,
						// 	entry.cost,
						// 	(int)entry.pos.size(), entry.pos.data(),
						// 	(int)entry.pos1.size(), entry.pos1.data(),
						// 	(int)entry.pos2.size(), entry.pos2.data(),
						// 	(int)entry.pos3.size(), entry.pos3.data(),
						// 	(int)entry.base_form.size(), entry.base_form.data(),
						// 	(int)entry.reading.size(), entry.reading.data(),
						// 	(int)entry.note.size(), entry.note.data()
						// );
						// std::u16string u16 = convert_utf8_to_utf16(entry.surface.data());
						DicEntry entry {
							.surface = std::string(words[DF_SURFACE]),
							.left_id = std::string(words[DF_LEFT_ID]),
							.right_id = std::string(words[DF_RIGHT_ID]),
							.cost = std::string(words[DF_COST]).c_str(),
							.pos = std::string(words[DF_POS]),
							.pos1 = std::string(words[DF_POS1]),
							.pos2 = std::string(words[DF_POS2]),
							.pos3 = std::string(words[DF_POS3]),
							.base_form = std::string(words[DF_BASE_FORM]),
							.reading = std::string(words[DF_READING]),
							.note = std::string(words[DF_NOTE])
						};
						std::u16string u16_surface = convert_utf8_to_utf16(entry.surface.c_str());
						std::u16string u16_reading = convert_utf8_to_utf16(entry.reading.c_str());
						if (entry.note.find("Wikipedia") != std::string::npos) {
							if (is_rejected(u16_surface)) continue;
						}
						if (to_katakana(&u16_reading)) {
							std::string arr[11];
							arr[DF_SURFACE] = entry.surface;
							arr[DF_LEFT_ID] = entry.left_id;
							arr[DF_RIGHT_ID] = entry.right_id;
							arr[DF_COST] = entry.cost;
							arr[DF_POS] = entry.pos;
							// arr[DF_POS1] = entry.pos1;
							// arr[DF_POS2] = entry.pos2;
							// arr[DF_POS3] = entry.pos3;
							// arr[DF_BASE_FORM] = entry.base_form;
							arr[DF_READING] = convert_utf16_to_utf8(u16_reading.c_str());
							// arr[DF_NOTE] = entry.note;
							for (size_t i = 0; i < 11; i++) {
								if (i > 0) printf(",");
								if (arr[i].empty()) {
									putchar('*');
								} else {
									printf("%s", arr[i].c_str());
								}
							}
							putchar('\n');
						}
					}
				}
			}
		}
		close(fd);
	}
	return 0;
}
