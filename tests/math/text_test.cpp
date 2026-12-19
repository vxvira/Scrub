// Tests for the text family: text_ops, text_format, text_match, text_dist, text_codec.
// Expected values were generated with Python 3.15 (str methods, re, fnmatch, hashlib, zlib, base64, urllib, csv, json,
// unicodedata, textwrap) or are published reference values (NIST SHA vectors, Soundex tables, Jaro-Winkler papers).
// Regenerate with target/scratch/math7/gen_text_tests.py; do not edit the generated blocks by hand.
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "check.hpp"
#include "scrub/math/text_codec.hpp"
#include "scrub/math/text_dist.hpp"
#include "scrub/math/text_format.hpp"
#include "scrub/math/text_match.hpp"
#include "scrub/math/text_ops.hpp"

using namespace scrub::math;
using VS = std::vector<std::string>;

#define EQS(actual, expected) do { ++scrub_test::checks(); const std::string a_ = (actual); const std::string e_ = (expected); if (a_ != e_) { ++scrub_test::failures(); std::printf("  %s:%d %s\n    got  [%s]\n    want [%s]\n", __FILE__, __LINE__, #actual, a_.c_str(), e_.c_str()); } } while (0)
#define EQI(actual, expected) do { ++scrub_test::checks(); const long long a_ = (actual); const long long e_ = (expected); if (a_ != e_) { ++scrub_test::failures(); std::printf("  %s:%d %s = %lld, expected %lld\n", __FILE__, __LINE__, #actual, a_, e_); } } while (0)
#define EQV(actual, expected) do { ++scrub_test::checks(); const VS a_ = (actual); const VS e_ = (expected); if (a_ != e_) { ++scrub_test::failures(); std::printf("  %s:%d %s: vectors differ (got %zu, want %zu)\n", __FILE__, __LINE__, #actual, a_.size(), e_.size()); for (const auto& x : a_) std::printf("    got  [%s]\n", x.c_str()); for (const auto& x : e_) std::printf("    want [%s]\n", x.c_str()); } } while (0)

TEST(case_mapping) {
  EQS(upper(""), "");
  EQS(lower(""), "");
  EQS(swapcase(""), "");
  EQS(upper("Hello World"), "HELLO WORLD");
  EQS(lower("Hello World"), "hello world");
  EQS(swapcase("Hello World"), "hELLO wORLD");
  EQS(upper("hELLO wORLD 123"), "HELLO WORLD 123");
  EQS(lower("hELLO wORLD 123"), "hello world 123");
  EQS(swapcase("hELLO wORLD 123"), "Hello World 123");
  EQS(upper("ÀÉÎÕÜ àéîõü"), "ÀÉÎÕÜ ÀÉÎÕÜ");
  EQS(lower("ÀÉÎÕÜ àéîõü"), "àéîõü àéîõü");
  EQS(swapcase("ÀÉÎÕÜ àéîõü"), "àéîõü ÀÉÎÕÜ");
  EQS(upper("çéñ Ç É Ñ"), "ÇÉÑ Ç É Ñ");
  EQS(lower("çéñ Ç É Ñ"), "çéñ ç é ñ");
  EQS(swapcase("çéñ Ç É Ñ"), "ÇÉÑ ç é ñ");
  EQS(upper("ΑΒΓ αβγ δ"), "ΑΒΓ ΑΒΓ Δ");
  EQS(lower("ΑΒΓ αβγ δ"), "αβγ αβγ δ");
  EQS(swapcase("ΑΒΓ αβγ δ"), "αβγ ΑΒΓ Δ");
  EQS(upper("Привет Мир"), "ПРИВЕТ МИР");
  EQS(lower("Привет Мир"), "привет мир");
  EQS(swapcase("Привет Мир"), "пРИВЕТ мИР");
  EQS(upper("ĀāĂăĄą ŁłŃń"), "ĀĀĂĂĄĄ ŁŁŃŃ");
  EQS(lower("ĀāĂăĄą ŁłŃń"), "āāăăąą łłńń");
  EQS(swapcase("ĀāĂăĄą ŁłŃń"), "āĀăĂąĄ łŁńŃ");
  EQS(upper("ẠẢẤ ạảấ"), "ẠẢẤ ẠẢẤ");
  EQS(lower("ẠẢẤ ạảấ"), "ạảấ ạảấ");
  EQS(swapcase("ẠẢẤ ạảấ"), "ạảấ ẠẢẤ");
  EQS(upper("naïve café"), "NAÏVE CAFÉ");
  EQS(lower("naïve café"), "naïve café");
  EQS(swapcase("naïve café"), "NAÏVE CAFÉ");
  EQS(upper("ŸÿŹźŻż"), "ŸŸŹŹŻŻ");
  EQS(lower("ŸÿŹźŻż"), "ÿÿźźżż");
  EQS(swapcase("ŸÿŹźŻż"), "ÿŸźŹżŻ");
  EQS(upper("straße"), "STRASSE");
  EQS(capitalize("hello WORLD"), "Hello world");
  EQS(capitalize("élan VITAL"), "Élan vital");
  EQS(capitalize(""), "");
  EQS(capitalize("123abc"), "123abc");
  EQS(capitalize("ÀB"), "Àb");
  EQS(capitalize("ωmega"), "Ωmega");
  EQS(capitalize("ёж"), "Ёж");
  EQS(title_case("hello world"), "Hello World");
  EQS(title_case("they're here"), "They're Here");
  EQS(title_case("3rd place"), "3rd Place");
  EQS(title_case("o'neil-smith"), "O'neil-Smith");
  EQS(title_case("ÉCOLE normale"), "École Normale");
  EQS(title_case(""), "");
  EQS(title_case("a"), "A");
  EQS(title_case("  two  spaces "), "  Two  Spaces ");
  EQS(title_case("'tis the season"), "'Tis The Season");
  EQS(title_case("snake_case_name"), "Snake_Case_Name");
  EQS(title_case("hello,world"), "Hello,World");
}
TEST(trim_family) {
  EQS(trim("  a b  "), "a b");
  EQS(ltrim("  a b  "), "a b  ");
  EQS(rtrim("  a b  "), "  a b");
  EQS(trim("\t\n x \r\n"), "x");
  EQS(ltrim("\t\n x \r\n"), "x \r\n");
  EQS(rtrim("\t\n x \r\n"), "\t\n x");
  EQS(trim(""), "");
  EQS(ltrim(""), "");
  EQS(rtrim(""), "");
  EQS(trim("   "), "");
  EQS(ltrim("   "), "");
  EQS(rtrim("   "), "");
  EQS(trim("no-trim"), "no-trim");
  EQS(ltrim("no-trim"), "no-trim");
  EQS(rtrim("no-trim"), "no-trim");
  EQS(trim("\u00a0nbsp\u3000"), "nbsp");
  EQS(ltrim("\u00a0nbsp\u3000"), "nbsp\u3000");
  EQS(rtrim("\u00a0nbsp\u3000"), "\u00a0nbsp");
  EQS(trim(" é "), "é");
  EQS(ltrim(" é "), "é ");
  EQS(rtrim(" é "), " é");
  EQS(trim("\u2003em\u2009"), "em");
  EQS(ltrim("\u2003em\u2009"), "em\u2009");
  EQS(rtrim("\u2003em\u2009"), "\u2003em");
  EQS(strip_chars("xxhixx", "x"), "hi");
  EQS(lstrip_chars("xxhixx", "x"), "hixx");
  EQS(rstrip_chars("xxhixx", "x"), "xxhi");
  EQS(strip_chars("--a-b--", "-"), "a-b");
  EQS(lstrip_chars("--a-b--", "-"), "a-b--");
  EQS(rstrip_chars("--a-b--", "-"), "--a-b");
  EQS(strip_chars("éaé", "é"), "a");
  EQS(lstrip_chars("éaé", "é"), "aé");
  EQS(rstrip_chars("éaé", "é"), "éa");
  EQS(strip_chars("abcba", "ab"), "c");
  EQS(lstrip_chars("abcba", "ab"), "cba");
  EQS(rstrip_chars("abcba", "ab"), "abc");
  EQS(strip_chars("", "x"), "");
  EQS(lstrip_chars("", "x"), "");
  EQS(rstrip_chars("", "x"), "");
  EQS(strip_chars("abc", ""), "abc");
  EQS(lstrip_chars("abc", ""), "abc");
  EQS(rstrip_chars("abc", ""), "abc");
  EQS(strip_chars("  hi  ", " "), "hi");
  EQS(lstrip_chars("  hi  ", " "), "hi  ");
  EQS(rstrip_chars("  hi  ", " "), "  hi");
  EQS(strip_chars("123abc456", "0123456789"), "abc");
  EQS(lstrip_chars("123abc456", "0123456789"), "abc456");
  EQS(rstrip_chars("123abc456", "0123456789"), "123abc");
  EQS(remove_prefix("prefix-body", "prefix-"), "body");
  EQS(remove_prefix("body", "prefix-"), "body");
  EQS(remove_prefix("body", ""), "body");
  EQS(remove_prefix("éclair", "é"), "clair");
  EQS(remove_prefix("abc", "abc"), "");
  EQS(remove_suffix("file.txt", ".txt"), "file");
  EQS(remove_suffix("file.txt", ".csv"), "file.txt");
  EQS(remove_suffix("file", ""), "file");
  EQS(remove_suffix("naïve", "ïve"), "na");
  EQS(remove_suffix("abc", "abc"), "");
}
TEST(replace_family) {
  EQS(replace_text("a-b-c", "-", "+"), "a+b+c");
  EQS(replace_first("a-b-c", "-", "+"), "a+b-c");
  EQS(replace_last("a-b-c", "-", "+"), "a-b+c");
  EQS(remove_text("a-b-c", "-"), "abc");
  EQS(replace_text("aaaa", "aa", "b"), "bb");
  EQS(replace_first("aaaa", "aa", "b"), "baa");
  EQS(replace_last("aaaa", "aa", "b"), "aab");
  EQS(remove_text("aaaa", "aa"), "");
  EQS(replace_text("héllo wörld", "ö", "o"), "héllo world");
  EQS(replace_first("héllo wörld", "ö", "o"), "héllo world");
  EQS(replace_last("héllo wörld", "ö", "o"), "héllo world");
  EQS(remove_text("héllo wörld", "ö"), "héllo wrld");
  EQS(replace_text("abc", "x", "y"), "abc");
  EQS(replace_first("abc", "x", "y"), "abc");
  EQS(replace_last("abc", "x", "y"), "abc");
  EQS(remove_text("abc", "x"), "abc");
  EQS(replace_text("", "a", "b"), "");
  EQS(replace_first("", "a", "b"), "");
  EQS(replace_last("", "a", "b"), "");
  EQS(remove_text("", "a"), "");
  EQS(replace_text("banana", "an", ""), "ba");
  EQS(replace_first("banana", "an", ""), "bana");
  EQS(replace_last("banana", "an", ""), "bana");
  EQS(remove_text("banana", "an"), "ba");
  EQS(replace_text("one two one", "one", "1"), "1 two 1");
  EQS(replace_first("one two one", "one", "1"), "1 two one");
  EQS(replace_last("one two one", "one", "1"), "one two 1");
  EQS(remove_text("one two one", "one"), " two ");
  EQS(replace_text("aXbXc", "X", "XX"), "aXXbXXc");
  EQS(replace_first("aXbXc", "X", "XX"), "aXXbXc");
  EQS(replace_last("aXbXc", "X", "XX"), "aXbXXc");
  EQS(remove_text("aXbXc", "X"), "abc");
  EQS(replace_text("abc", "", "x"), "abc");
  EQS(replace_first("abc", "", "x"), "abc");
  EQS(translate_chars("hello world", "lo", "01"), "he001 w1r0d");
  EQS(translate_chars("a-b_c", "-_", "  "), "a b c");
  EQS(translate_chars("abcabc", "abc", "xy"), "xyxy");
  EQS(translate_chars("héllo", "é", "e"), "hello");
  EQS(translate_chars("abc", "", "x"), "abc");
  EQS(delete_chars("hello world", "lo"), "he wrd");
  EQS(keep_chars("hello world", "lo"), "llool");
  EQS(delete_chars("a1b2c3", "0123456789"), "abc");
  EQS(keep_chars("a1b2c3", "0123456789"), "123");
  EQS(delete_chars("", "x"), "");
  EQS(keep_chars("", "x"), "");
  EQS(delete_chars("héllo", "éh"), "llo");
  EQS(keep_chars("héllo", "éh"), "hé");
  EQS(only_digits("tel: +1 (555) 010-2030"), "15550102030");
  EQS(only_letters("a1b2 c3é"), "abcé");
  EQS(only_alnum("a-1 b_2é!"), "a1b2é");
}
TEST(search_family) {
  EQI(find("hello world", "o"), 4);
  EQI(rfind("hello world", "o"), 7);
  CHECK((contains_text("hello world", "o")) == true);
  CHECK((starts_with("hello world", "o")) == false);
  CHECK((ends_with("hello world", "o")) == false);
  EQI(count_substring("hello world", "o"), 2);
  EQI(count_substring("hello world", "o", true), 2);
  EQI(find_from("hello world", "o", 0), 4);
  EQI(find_from("hello world", "o", 2), 4);
  EQI(find_from("hello world", "o", 5), 7);
  EQI(find_from("hello world", "o", 20), -1);
  EQI(find("añb añb", "b"), 2);
  EQI(rfind("añb añb", "b"), 6);
  CHECK((contains_text("añb añb", "b")) == true);
  CHECK((starts_with("añb añb", "b")) == false);
  CHECK((ends_with("añb añb", "b")) == true);
  EQI(count_substring("añb añb", "b"), 2);
  EQI(count_substring("añb añb", "b", true), 2);
  EQI(find_from("añb añb", "b", 0), 2);
  EQI(find_from("añb añb", "b", 2), 2);
  EQI(find_from("añb añb", "b", 5), 6);
  EQI(find_from("añb añb", "b", 20), -1);
  EQI(find("añb añb", "ñ"), 1);
  EQI(rfind("añb añb", "ñ"), 5);
  CHECK((contains_text("añb añb", "ñ")) == true);
  CHECK((starts_with("añb añb", "ñ")) == false);
  CHECK((ends_with("añb añb", "ñ")) == false);
  EQI(count_substring("añb añb", "ñ"), 2);
  EQI(count_substring("añb añb", "ñ", true), 2);
  EQI(find_from("añb añb", "ñ", 0), 1);
  EQI(find_from("añb añb", "ñ", 2), 5);
  EQI(find_from("añb añb", "ñ", 5), 5);
  EQI(find_from("añb añb", "ñ", 20), -1);
  EQI(find("aaaa", "aa"), 0);
  EQI(rfind("aaaa", "aa"), 2);
  CHECK((contains_text("aaaa", "aa")) == true);
  CHECK((starts_with("aaaa", "aa")) == true);
  CHECK((ends_with("aaaa", "aa")) == true);
  EQI(count_substring("aaaa", "aa"), 2);
  EQI(count_substring("aaaa", "aa", true), 3);
  EQI(find_from("aaaa", "aa", 0), 0);
  EQI(find_from("aaaa", "aa", 2), 2);
  EQI(find_from("aaaa", "aa", 5), -1);
  EQI(find_from("aaaa", "aa", 20), -1);
  EQI(find("abc", ""), 0);
  EQI(rfind("abc", ""), 3);
  CHECK((contains_text("abc", "")) == true);
  CHECK((starts_with("abc", "")) == true);
  CHECK((ends_with("abc", "")) == true);
  EQI(find_from("abc", "", 0), 0);
  EQI(find_from("abc", "", 2), 2);
  EQI(find_from("abc", "", 5), -1);
  EQI(find_from("abc", "", 20), -1);
  EQI(find("", "a"), -1);
  EQI(rfind("", "a"), -1);
  CHECK((contains_text("", "a")) == false);
  CHECK((starts_with("", "a")) == false);
  CHECK((ends_with("", "a")) == false);
  EQI(count_substring("", "a"), 0);
  EQI(count_substring("", "a", true), 0);
  EQI(find_from("", "a", 0), -1);
  EQI(find_from("", "a", 2), -1);
  EQI(find_from("", "a", 5), -1);
  EQI(find_from("", "a", 20), -1);
  EQI(find("日本語日本", "本"), 1);
  EQI(rfind("日本語日本", "本"), 4);
  CHECK((contains_text("日本語日本", "本")) == true);
  CHECK((starts_with("日本語日本", "本")) == false);
  CHECK((ends_with("日本語日本", "本")) == true);
  EQI(count_substring("日本語日本", "本"), 2);
  EQI(count_substring("日本語日本", "本", true), 2);
  EQI(find_from("日本語日本", "本", 0), 1);
  EQI(find_from("日本語日本", "本", 2), 4);
  EQI(find_from("日本語日本", "本", 5), -1);
  EQI(find_from("日本語日本", "本", 20), -1);
  EQI(find("abc", "abcd"), -1);
  EQI(rfind("abc", "abcd"), -1);
  CHECK((contains_text("abc", "abcd")) == false);
  CHECK((starts_with("abc", "abcd")) == false);
  CHECK((ends_with("abc", "abcd")) == false);
  EQI(count_substring("abc", "abcd"), 0);
  EQI(count_substring("abc", "abcd", true), 0);
  EQI(find_from("abc", "abcd", 0), -1);
  EQI(find_from("abc", "abcd", 2), -1);
  EQI(find_from("abc", "abcd", 5), -1);
  EQI(find_from("abc", "abcd", 20), -1);
  EQI(find("abcABC", "ABC"), 3);
  EQI(rfind("abcABC", "ABC"), 3);
  CHECK((contains_text("abcABC", "ABC")) == true);
  CHECK((starts_with("abcABC", "ABC")) == false);
  CHECK((ends_with("abcABC", "ABC")) == true);
  EQI(count_substring("abcABC", "ABC"), 1);
  EQI(count_substring("abcABC", "ABC", true), 1);
  EQI(find_from("abcABC", "ABC", 0), 3);
  EQI(find_from("abcABC", "ABC", 2), 3);
  EQI(find_from("abcABC", "ABC", 5), -1);
  EQI(find_from("abcABC", "ABC", 20), -1);
  EQI(count_substring("abc", ""), 0);
  EQI(find_from("abc", "a", -3), 0);
  CHECK((contains_ignore_case("Hello World", "WORLD")) == true);
  CHECK((contains_ignore_case("Héllo", "HÉL")) == true);
  CHECK((contains_ignore_case("abc", "d")) == false);
  CHECK((contains_any_text("hello world", (VS{"xyz", "wor"}))) == true);
  CHECK((contains_any_text("hello world", (VS{"xyz", ""}))) == false);
  CHECK((contains_any_text("hello", (VS{}))) == false);
  CHECK((contains_all_text("hello world", (VS{"hel", "wor"}))) == true);
  CHECK((contains_all_text("hello world", (VS{"hel", "zzz"}))) == false);
  CHECK((contains_all_text("hello", (VS{}))) == false);
}
TEST(slice_family) {
  EQS(substr("hello", 0, 2), "he");
  EQS(substr("hello", 1, 3), "ell");
  EQS(substr("hello", 2, 100), "llo");
  EQS(substr("hello", -2, 5), "lo");
  EQS(substr("hello", -100, 3), "");
  EQS(substr("hello", 10, 2), "");
  EQS(substr("hello", 1, 0), "");
  EQS(substr("hello", 1, -1), "");
  EQS(substr("hello", -3, 2), "ll");
  EQS(slice_text("hello", 0, 2), "he");
  EQS(slice_text("hello", 1, -1), "ell");
  EQS(slice_text("hello", -3, -1), "ll");
  EQS(slice_text("hello", 2, 1), "");
  EQS(slice_text("hello", -100, 100), "hello");
  EQS(slice_text("hello", 3, 3), "");
  EQS(left_chars("hello", 0), "");
  EQS(right_chars("hello", 0), "");
  EQS(left_chars("hello", 1), "h");
  EQS(right_chars("hello", 1), "o");
  EQS(left_chars("hello", 3), "hel");
  EQS(right_chars("hello", 3), "llo");
  EQS(left_chars("hello", 100), "hello");
  EQS(right_chars("hello", 100), "hello");
  EQS(left_chars("hello", -1), "");
  EQS(right_chars("hello", -1), "");
  EQS(char_at("hello", 0), "h");
  EQS(char_at("hello", 1), "e");
  EQS(char_at("hello", -1), "o");
  EQS(char_at("hello", 99), "");
  EQS(char_at("hello", -99), "");
  EQS(substr("añb€😀z", 0, 2), "añ");
  EQS(substr("añb€😀z", 1, 3), "ñb€");
  EQS(substr("añb€😀z", 2, 100), "b€😀z");
  EQS(substr("añb€😀z", -2, 5), "😀z");
  EQS(substr("añb€😀z", -100, 3), "");
  EQS(substr("añb€😀z", 10, 2), "");
  EQS(substr("añb€😀z", 1, 0), "");
  EQS(substr("añb€😀z", 1, -1), "");
  EQS(substr("añb€😀z", -3, 2), "€😀");
  EQS(slice_text("añb€😀z", 0, 2), "añ");
  EQS(slice_text("añb€😀z", 1, -1), "ñb€😀");
  EQS(slice_text("añb€😀z", -3, -1), "€😀");
  EQS(slice_text("añb€😀z", 2, 1), "");
  EQS(slice_text("añb€😀z", -100, 100), "añb€😀z");
  EQS(slice_text("añb€😀z", 3, 3), "");
  EQS(left_chars("añb€😀z", 0), "");
  EQS(right_chars("añb€😀z", 0), "");
  EQS(left_chars("añb€😀z", 1), "a");
  EQS(right_chars("añb€😀z", 1), "z");
  EQS(left_chars("añb€😀z", 3), "añb");
  EQS(right_chars("añb€😀z", 3), "€😀z");
  EQS(left_chars("añb€😀z", 100), "añb€😀z");
  EQS(right_chars("añb€😀z", 100), "añb€😀z");
  EQS(left_chars("añb€😀z", -1), "");
  EQS(right_chars("añb€😀z", -1), "");
  EQS(char_at("añb€😀z", 0), "a");
  EQS(char_at("añb€😀z", 1), "ñ");
  EQS(char_at("añb€😀z", -1), "z");
  EQS(char_at("añb€😀z", 99), "");
  EQS(char_at("añb€😀z", -99), "");
  EQS(substr("", 0, 2), "");
  EQS(substr("", 1, 3), "");
  EQS(substr("", 2, 100), "");
  EQS(substr("", -2, 5), "");
  EQS(substr("", -100, 3), "");
  EQS(substr("", 10, 2), "");
  EQS(substr("", 1, 0), "");
  EQS(substr("", 1, -1), "");
  EQS(substr("", -3, 2), "");
  EQS(slice_text("", 0, 2), "");
  EQS(slice_text("", 1, -1), "");
  EQS(slice_text("", -3, -1), "");
  EQS(slice_text("", 2, 1), "");
  EQS(slice_text("", -100, 100), "");
  EQS(slice_text("", 3, 3), "");
  EQS(left_chars("", 0), "");
  EQS(right_chars("", 0), "");
  EQS(left_chars("", 1), "");
  EQS(right_chars("", 1), "");
  EQS(left_chars("", 3), "");
  EQS(right_chars("", 3), "");
  EQS(left_chars("", 100), "");
  EQS(right_chars("", 100), "");
  EQS(left_chars("", -1), "");
  EQS(right_chars("", -1), "");
  EQS(char_at("", 0), "");
  EQS(char_at("", 1), "");
  EQS(char_at("", -1), "");
  EQS(char_at("", 99), "");
  EQS(char_at("", -99), "");
  EQS(substr("日本語", 0, 2), "日本");
  EQS(substr("日本語", 1, 3), "本語");
  EQS(substr("日本語", 2, 100), "語");
  EQS(substr("日本語", -2, 5), "本語");
  EQS(substr("日本語", -100, 3), "");
  EQS(substr("日本語", 10, 2), "");
  EQS(substr("日本語", 1, 0), "");
  EQS(substr("日本語", 1, -1), "");
  EQS(substr("日本語", -3, 2), "日本");
  EQS(slice_text("日本語", 0, 2), "日本");
  EQS(slice_text("日本語", 1, -1), "本");
  EQS(slice_text("日本語", -3, -1), "日本");
  EQS(slice_text("日本語", 2, 1), "");
  EQS(slice_text("日本語", -100, 100), "日本語");
  EQS(slice_text("日本語", 3, 3), "");
  EQS(left_chars("日本語", 0), "");
  EQS(right_chars("日本語", 0), "");
  EQS(left_chars("日本語", 1), "日");
  EQS(right_chars("日本語", 1), "語");
  EQS(left_chars("日本語", 3), "日本語");
  EQS(right_chars("日本語", 3), "日本語");
  EQS(left_chars("日本語", 100), "日本語");
  EQS(right_chars("日本語", 100), "日本語");
  EQS(left_chars("日本語", -1), "");
  EQS(right_chars("日本語", -1), "");
  EQS(char_at("日本語", 0), "日");
  EQS(char_at("日本語", 1), "本");
  EQS(char_at("日本語", -1), "語");
  EQS(char_at("日本語", 99), "");
  EQS(char_at("日本語", -99), "");
  EQS(mid_chars("spreadsheet", 1, 3), "spr");
  EQS(mid_chars("spreadsheet", 4, 100), "eadsheet");
  EQS(mid_chars("spreadsheet", 0, 3), "");
  EQS(mid_chars("añb", 2, 1), "ñ");
  EQS(mid_chars("abc", 3, 5), "c");
  EQS(mid_chars("abc", 4, 1), "");
  EQS(mid_chars("abc", 1, -1), "");
  EQS(insert_text("hello", 2, "XX"), "heXXllo");
  EQS(insert_text("hello", 0, ">"), ">hello");
  EQS(insert_text("hello", 5, "!"), "hello!");
  EQS(insert_text("hello", 99, "!"), "hello!");
  EQS(insert_text("hello", -3, "<"), "<hello");
  EQS(insert_text("añb", 1, "é"), "aéñb");
  EQS(text_before("key=value=more", "="), "key");
  EQS(text_after("key=value=more", "="), "value=more");
  EQS(text_before_last("key=value=more", "="), "key=value");
  EQS(text_after_last("key=value=more", "="), "more");
  EQS(text_before("novalue", "="), "");
  EQS(text_after("novalue", "="), "");
  EQS(text_before_last("novalue", "="), "");
  EQS(text_after_last("novalue", "="), "");
  EQS(text_before("a::b::c", "::"), "a");
  EQS(text_after("a::b::c", "::"), "b::c");
  EQS(text_before_last("a::b::c", "::"), "a::b");
  EQS(text_after_last("a::b::c", "::"), "c");
  EQS(text_before("", "="), "");
  EQS(text_after("", "="), "");
  EQS(text_before_last("", "="), "");
  EQS(text_after_last("", "="), "");
  EQS(text_before("x", ""), "");
  EQS(text_after("x", ""), "");
  EQS(text_before_last("x", ""), "");
  EQS(text_after_last("x", ""), "");
  EQS(text_between("f(x) = (y)", "(", ")"), "x");
  EQS(text_between("[a][b]", "[", "]"), "a");
  EQS(text_between("no brackets", "[", "]"), "");
  EQS(text_between("<<a>>", "<<", ">>"), "a");
  EQS(text_between("(open", "(", ")"), "");
  EQS(text_between("x", "", ")"), "");
}
TEST(padding_family) {
  EQS(pad_left("ab", 0), "ab");
  EQS(pad_right("ab", 0), "ab");
  EQS(center("ab", 0), "ab");
  EQS(pad_left("ab", 0, "*"), "ab");
  EQS(pad_right("ab", 0, "é"), "ab");
  EQS(center("ab", 0, "-"), "ab");
  EQS(zfill("ab", 0), "ab");
  EQS(pad_left("ab", 1), "ab");
  EQS(pad_right("ab", 1), "ab");
  EQS(center("ab", 1), "ab");
  EQS(pad_left("ab", 1, "*"), "ab");
  EQS(pad_right("ab", 1, "é"), "ab");
  EQS(center("ab", 1, "-"), "ab");
  EQS(zfill("ab", 1), "ab");
  EQS(pad_left("ab", 5), "   ab");
  EQS(pad_right("ab", 5), "ab   ");
  EQS(center("ab", 5), "  ab ");
  EQS(pad_left("ab", 5, "*"), "***ab");
  EQS(pad_right("ab", 5, "é"), "abééé");
  EQS(center("ab", 5, "-"), "--ab-");
  EQS(zfill("ab", 5), "000ab");
  EQS(pad_left("ab", 6), "    ab");
  EQS(pad_right("ab", 6), "ab    ");
  EQS(center("ab", 6), "  ab  ");
  EQS(pad_left("ab", 6, "*"), "****ab");
  EQS(pad_right("ab", 6, "é"), "abéééé");
  EQS(center("ab", 6, "-"), "--ab--");
  EQS(zfill("ab", 6), "0000ab");
  EQS(pad_left("ab", 7), "     ab");
  EQS(pad_right("ab", 7), "ab     ");
  EQS(center("ab", 7), "   ab  ");
  EQS(pad_left("ab", 7, "*"), "*****ab");
  EQS(pad_right("ab", 7, "é"), "abééééé");
  EQS(center("ab", 7, "-"), "---ab--");
  EQS(zfill("ab", 7), "00000ab");
  EQS(pad_left("", 0), "");
  EQS(pad_right("", 0), "");
  EQS(center("", 0), "");
  EQS(pad_left("", 0, "*"), "");
  EQS(pad_right("", 0, "é"), "");
  EQS(center("", 0, "-"), "");
  EQS(zfill("", 0), "");
  EQS(pad_left("", 1), " ");
  EQS(pad_right("", 1), " ");
  EQS(center("", 1), " ");
  EQS(pad_left("", 1, "*"), "*");
  EQS(pad_right("", 1, "é"), "é");
  EQS(center("", 1, "-"), "-");
  EQS(zfill("", 1), "0");
  EQS(pad_left("", 5), "     ");
  EQS(pad_right("", 5), "     ");
  EQS(center("", 5), "     ");
  EQS(pad_left("", 5, "*"), "*****");
  EQS(pad_right("", 5, "é"), "ééééé");
  EQS(center("", 5, "-"), "-----");
  EQS(zfill("", 5), "00000");
  EQS(pad_left("", 6), "      ");
  EQS(pad_right("", 6), "      ");
  EQS(center("", 6), "      ");
  EQS(pad_left("", 6, "*"), "******");
  EQS(pad_right("", 6, "é"), "éééééé");
  EQS(center("", 6, "-"), "------");
  EQS(zfill("", 6), "000000");
  EQS(pad_left("", 7), "       ");
  EQS(pad_right("", 7), "       ");
  EQS(center("", 7), "       ");
  EQS(pad_left("", 7, "*"), "*******");
  EQS(pad_right("", 7, "é"), "ééééééé");
  EQS(center("", 7, "-"), "-------");
  EQS(zfill("", 7), "0000000");
  EQS(pad_left("añb", 0), "añb");
  EQS(pad_right("añb", 0), "añb");
  EQS(center("añb", 0), "añb");
  EQS(pad_left("añb", 0, "*"), "añb");
  EQS(pad_right("añb", 0, "é"), "añb");
  EQS(center("añb", 0, "-"), "añb");
  EQS(zfill("añb", 0), "añb");
  EQS(pad_left("añb", 1), "añb");
  EQS(pad_right("añb", 1), "añb");
  EQS(center("añb", 1), "añb");
  EQS(pad_left("añb", 1, "*"), "añb");
  EQS(pad_right("añb", 1, "é"), "añb");
  EQS(center("añb", 1, "-"), "añb");
  EQS(zfill("añb", 1), "añb");
  EQS(pad_left("añb", 5), "  añb");
  EQS(pad_right("añb", 5), "añb  ");
  EQS(center("añb", 5), " añb ");
  EQS(pad_left("añb", 5, "*"), "**añb");
  EQS(pad_right("añb", 5, "é"), "añbéé");
  EQS(center("añb", 5, "-"), "-añb-");
  EQS(zfill("añb", 5), "00añb");
  EQS(pad_left("añb", 6), "   añb");
  EQS(pad_right("añb", 6), "añb   ");
  EQS(center("añb", 6), " añb  ");
  EQS(pad_left("añb", 6, "*"), "***añb");
  EQS(pad_right("añb", 6, "é"), "añbééé");
  EQS(center("añb", 6, "-"), "-añb--");
  EQS(zfill("añb", 6), "000añb");
  EQS(pad_left("añb", 7), "    añb");
  EQS(pad_right("añb", 7), "añb    ");
  EQS(center("añb", 7), "  añb  ");
  EQS(pad_left("añb", 7, "*"), "****añb");
  EQS(pad_right("añb", 7, "é"), "añbéééé");
  EQS(center("añb", 7, "-"), "--añb--");
  EQS(zfill("añb", 7), "0000añb");
  EQS(pad_left("abcdef", 0), "abcdef");
  EQS(pad_right("abcdef", 0), "abcdef");
  EQS(center("abcdef", 0), "abcdef");
  EQS(pad_left("abcdef", 0, "*"), "abcdef");
  EQS(pad_right("abcdef", 0, "é"), "abcdef");
  EQS(center("abcdef", 0, "-"), "abcdef");
  EQS(zfill("abcdef", 0), "abcdef");
  EQS(pad_left("abcdef", 1), "abcdef");
  EQS(pad_right("abcdef", 1), "abcdef");
  EQS(center("abcdef", 1), "abcdef");
  EQS(pad_left("abcdef", 1, "*"), "abcdef");
  EQS(pad_right("abcdef", 1, "é"), "abcdef");
  EQS(center("abcdef", 1, "-"), "abcdef");
  EQS(zfill("abcdef", 1), "abcdef");
  EQS(pad_left("abcdef", 5), "abcdef");
  EQS(pad_right("abcdef", 5), "abcdef");
  EQS(center("abcdef", 5), "abcdef");
  EQS(pad_left("abcdef", 5, "*"), "abcdef");
  EQS(pad_right("abcdef", 5, "é"), "abcdef");
  EQS(center("abcdef", 5, "-"), "abcdef");
  EQS(zfill("abcdef", 5), "abcdef");
  EQS(pad_left("abcdef", 6), "abcdef");
  EQS(pad_right("abcdef", 6), "abcdef");
  EQS(center("abcdef", 6), "abcdef");
  EQS(pad_left("abcdef", 6, "*"), "abcdef");
  EQS(pad_right("abcdef", 6, "é"), "abcdef");
  EQS(center("abcdef", 6, "-"), "abcdef");
  EQS(zfill("abcdef", 6), "abcdef");
  EQS(pad_left("abcdef", 7), " abcdef");
  EQS(pad_right("abcdef", 7), "abcdef ");
  EQS(center("abcdef", 7), " abcdef");
  EQS(pad_left("abcdef", 7, "*"), "*abcdef");
  EQS(pad_right("abcdef", 7, "é"), "abcdefé");
  EQS(center("abcdef", 7, "-"), "-abcdef");
  EQS(zfill("abcdef", 7), "0abcdef");
  EQS(pad_left("日本", 0), "日本");
  EQS(pad_right("日本", 0), "日本");
  EQS(center("日本", 0), "日本");
  EQS(pad_left("日本", 0, "*"), "日本");
  EQS(pad_right("日本", 0, "é"), "日本");
  EQS(center("日本", 0, "-"), "日本");
  EQS(zfill("日本", 0), "日本");
  EQS(pad_left("日本", 1), "日本");
  EQS(pad_right("日本", 1), "日本");
  EQS(center("日本", 1), "日本");
  EQS(pad_left("日本", 1, "*"), "日本");
  EQS(pad_right("日本", 1, "é"), "日本");
  EQS(center("日本", 1, "-"), "日本");
  EQS(zfill("日本", 1), "日本");
  EQS(pad_left("日本", 5), "   日本");
  EQS(pad_right("日本", 5), "日本   ");
  EQS(center("日本", 5), "  日本 ");
  EQS(pad_left("日本", 5, "*"), "***日本");
  EQS(pad_right("日本", 5, "é"), "日本ééé");
  EQS(center("日本", 5, "-"), "--日本-");
  EQS(zfill("日本", 5), "000日本");
  EQS(pad_left("日本", 6), "    日本");
  EQS(pad_right("日本", 6), "日本    ");
  EQS(center("日本", 6), "  日本  ");
  EQS(pad_left("日本", 6, "*"), "****日本");
  EQS(pad_right("日本", 6, "é"), "日本éééé");
  EQS(center("日本", 6, "-"), "--日本--");
  EQS(zfill("日本", 6), "0000日本");
  EQS(pad_left("日本", 7), "     日本");
  EQS(pad_right("日本", 7), "日本     ");
  EQS(center("日本", 7), "   日本  ");
  EQS(pad_left("日本", 7, "*"), "*****日本");
  EQS(pad_right("日本", 7, "é"), "日本ééééé");
  EQS(center("日本", 7, "-"), "---日本--");
  EQS(zfill("日本", 7), "00000日本");
  EQS(zfill("-42", 6), "-00042");
  EQS(zfill("+7", 6), "+00007");
  EQS(zfill("123", 6), "000123");
  EQS(zfill("-", 6), "-00000");
  EQS(zfill("", 6), "000000");
  EQS(pad_left("abc", 6, ""), "abc");
  EQS(truncate_text("The quick brown fox", 10, "..."), "The qui...");
  EQS(truncate_text("short", 10, "..."), "short");
  EQS(truncate_text("abcdef", 6, "..."), "abcdef");
  EQS(truncate_text("abcdefg", 6, "..."), "abc...");
  EQS(truncate_text("abcdefg", 3, "..."), "...");
  EQS(truncate_text("abcdefg", 2, "..."), "..");
  EQS(truncate_text("abcdefg", 0, "..."), "");
  EQS(truncate_text("日本語のテキスト", 5, "…"), "日本語の…");
  EQS(truncate_text("abc", -1, "..."), "");
  EQS(truncate_text("abcdefghijkl", 8), "abcde...");
  EQS(repeat_text("ab", 3), "ababab");
  EQS(repeat_text("ab", 0), "");
  EQS(repeat_text("ab", -2), "");
  EQS(repeat_text("", 5), "");
  EQS(repeat_text("é", 2), "éé");
  CHECK(repeat_text("abcdefghij", 100000000).empty());
  CHECK(repeat_text("a", 1000000).size() == 1000000);
  CHECK(pad_left("a", 1000000000000LL).empty());
  EQS(reverse_text(""), "");
  EQS(reverse_text("abc"), "cba");
  EQS(reverse_text("añb€😀z"), "z😀€bña");
  EQS(reverse_text("日本語"), "語本日");
}
TEST(split_join) {
  EQV(split_text("a,b,c", ","), (VS{"a", "b", "c"}));
  EQV(split_text("a,,b,", ","), (VS{"a", "", "b", ""}));
  EQV(split_text("", ","), (VS{""}));
  EQV(split_text("abc", ","), (VS{"abc"}));
  EQV(split_text("a::b::c", "::"), (VS{"a", "b", "c"}));
  EQV(split_text("éñé", "ñ"), (VS{"é", "é"}));
  EQV(split_text(",", ","), (VS{"", ""}));
  EQV(split_text("a b", " "), (VS{"a", "b"}));
  EQV(split_text("añ😀", ""), (VS{"a", "ñ", "😀"}));
  EQV(split_chars("añ😀"), (VS{"a", "ñ", "😀"}));
  EQV(split_chars(""), (VS{}));
  EQV(split_whitespace("  a  b\tc\n"), (VS{"a", "b", "c"}));
  EQV(split_whitespace(""), (VS{}));
  EQV(split_whitespace("   "), (VS{}));
  EQV(split_whitespace("one"), (VS{"one"}));
  EQV(split_whitespace(" é  ñ "), (VS{"é", "ñ"}));
  EQV(split_whitespace("a\u00a0b\u3000c"), (VS{"a", "b", "c"}));
  EQV(lines("a\nb\n"), (VS{"a", "b"}));
  EQV(lines("a\r\nb\rc"), (VS{"a", "b", "c"}));
  EQV(lines(""), (VS{}));
  EQV(lines("\n"), (VS{""}));
  EQV(lines("one"), (VS{"one"}));
  EQV(lines("a\n\nb"), (VS{"a", "", "b"}));
  EQV(lines("x\n\n"), (VS{"x", ""}));
  EQV(split_and_trim(" a , b ,, c ", ","), (VS{"a", "b", "c"}));
  EQV(split_and_trim("", ","), (VS{}));
  EQV(split_and_trim(" , ", ","), (VS{}));
  EQV(split_and_trim("x;y", ";"), (VS{"x", "y"}));
  EQS(join_texts((VS{"a", "b", "c"}), ", "), "a, b, c");
  EQS(join_texts((VS{}), ","), "");
  EQS(join_texts((VS{"x"}), ","), "x");
  EQS(join_texts((VS{"", ""}), "-"), "-");
  EQS(concat_text("foo", "bar"), "foobar");
  EQS(concat_text("", ""), "");
  EQS(concat_texts((VS{"a", "b", "c"})), "abc");
  EQS(concat_texts((VS{})), "");
  EQV(wrap_text("the quick brown fox jumps over the lazy dog", 10), (VS{"the quick", "brown fox", "jumps over", "the lazy", "dog"}));
  EQV(wrap_text("a verylongwordhere b", 5), (VS{"a", "verylongwordhere", "b"}));
  EQV(wrap_text("", 5), (VS{}));
  EQV(wrap_text("one two", 100), (VS{"one two"}));
  EQV(wrap_text("a b c", 1), (VS{"a", "b", "c"}));
  EQV(wrap_text("abc", 0), (VS{}));
  EQS(nth_field("a,b,c", ",", 0), "a");
  EQS(nth_field("a,b,c", ",", 2), "c");
  EQS(nth_field("a,b,c", ",", -1), "c");
  EQS(nth_field("a,b,c", ",", 3), "");
  EQS(nth_field("a,b,c", ",", -4), "");
  EQS(nth_field("", ",", 0), "");
  EQI(word_count("  the quick  brown fox "), 4);
  EQI(word_count(""), 0);
  EQS(nth_word("alpha beta gamma", 1), "beta");
  EQS(nth_word("alpha beta gamma", -1), "gamma");
  EQS(nth_word("alpha", 3), "");
  EQS(first_word("  hello world"), "hello");
  EQS(last_word("hello world  "), "world");
  EQS(first_word(""), "");
  EQI(line_count("a\nb\nc"), 3);
  EQI(line_count(""), 0);
}
TEST(predicates) {
  CHECK((is_alpha("")) == false);
  CHECK((is_alnum("")) == false);
  CHECK((is_digit("")) == false);
  CHECK((is_upper("")) == false);
  CHECK((is_lower("")) == false);
  CHECK((is_space("")) == false);
  CHECK((is_empty_text("")) == true);
  CHECK((is_blank("")) == true);
  CHECK((is_ascii("")) == true);
  CHECK((is_alpha("abc")) == true);
  CHECK((is_alnum("abc")) == true);
  CHECK((is_digit("abc")) == false);
  CHECK((is_upper("abc")) == false);
  CHECK((is_lower("abc")) == true);
  CHECK((is_space("abc")) == false);
  CHECK((is_empty_text("abc")) == false);
  CHECK((is_blank("abc")) == false);
  CHECK((is_ascii("abc")) == true);
  CHECK((is_alpha("ABC")) == true);
  CHECK((is_alnum("ABC")) == true);
  CHECK((is_digit("ABC")) == false);
  CHECK((is_upper("ABC")) == true);
  CHECK((is_lower("ABC")) == false);
  CHECK((is_space("ABC")) == false);
  CHECK((is_empty_text("ABC")) == false);
  CHECK((is_blank("ABC")) == false);
  CHECK((is_ascii("ABC")) == true);
  CHECK((is_alpha("abC")) == true);
  CHECK((is_alnum("abC")) == true);
  CHECK((is_digit("abC")) == false);
  CHECK((is_upper("abC")) == false);
  CHECK((is_lower("abC")) == false);
  CHECK((is_space("abC")) == false);
  CHECK((is_empty_text("abC")) == false);
  CHECK((is_blank("abC")) == false);
  CHECK((is_ascii("abC")) == true);
  CHECK((is_alpha("123")) == false);
  CHECK((is_alnum("123")) == true);
  CHECK((is_digit("123")) == true);
  CHECK((is_upper("123")) == false);
  CHECK((is_lower("123")) == false);
  CHECK((is_space("123")) == false);
  CHECK((is_empty_text("123")) == false);
  CHECK((is_blank("123")) == false);
  CHECK((is_ascii("123")) == true);
  CHECK((is_alpha("a1")) == false);
  CHECK((is_alnum("a1")) == true);
  CHECK((is_digit("a1")) == false);
  CHECK((is_upper("a1")) == false);
  CHECK((is_lower("a1")) == true);
  CHECK((is_space("a1")) == false);
  CHECK((is_empty_text("a1")) == false);
  CHECK((is_blank("a1")) == false);
  CHECK((is_ascii("a1")) == true);
  CHECK((is_alpha("a b")) == false);
  CHECK((is_alnum("a b")) == false);
  CHECK((is_digit("a b")) == false);
  CHECK((is_upper("a b")) == false);
  CHECK((is_lower("a b")) == true);
  CHECK((is_space("a b")) == false);
  CHECK((is_empty_text("a b")) == false);
  CHECK((is_blank("a b")) == false);
  CHECK((is_ascii("a b")) == true);
  CHECK((is_alpha(" ")) == false);
  CHECK((is_alnum(" ")) == false);
  CHECK((is_digit(" ")) == false);
  CHECK((is_upper(" ")) == false);
  CHECK((is_lower(" ")) == false);
  CHECK((is_space(" ")) == true);
  CHECK((is_empty_text(" ")) == false);
  CHECK((is_blank(" ")) == true);
  CHECK((is_ascii(" ")) == true);
  CHECK((is_alpha("\t\n")) == false);
  CHECK((is_alnum("\t\n")) == false);
  CHECK((is_digit("\t\n")) == false);
  CHECK((is_upper("\t\n")) == false);
  CHECK((is_lower("\t\n")) == false);
  CHECK((is_space("\t\n")) == true);
  CHECK((is_empty_text("\t\n")) == false);
  CHECK((is_blank("\t\n")) == true);
  CHECK((is_ascii("\t\n")) == true);
  CHECK((is_alpha("éñü")) == true);
  CHECK((is_alnum("éñü")) == true);
  CHECK((is_digit("éñü")) == false);
  CHECK((is_upper("éñü")) == false);
  CHECK((is_lower("éñü")) == true);
  CHECK((is_space("éñü")) == false);
  CHECK((is_empty_text("éñü")) == false);
  CHECK((is_blank("éñü")) == false);
  CHECK((is_ascii("éñü")) == false);
  CHECK((is_alpha("ÉÑÜ")) == true);
  CHECK((is_alnum("ÉÑÜ")) == true);
  CHECK((is_digit("ÉÑÜ")) == false);
  CHECK((is_upper("ÉÑÜ")) == true);
  CHECK((is_lower("ÉÑÜ")) == false);
  CHECK((is_space("ÉÑÜ")) == false);
  CHECK((is_empty_text("ÉÑÜ")) == false);
  CHECK((is_blank("ÉÑÜ")) == false);
  CHECK((is_ascii("ÉÑÜ")) == false);
  CHECK((is_alpha("Привет")) == true);
  CHECK((is_alnum("Привет")) == true);
  CHECK((is_digit("Привет")) == false);
  CHECK((is_upper("Привет")) == false);
  CHECK((is_lower("Привет")) == false);
  CHECK((is_space("Привет")) == false);
  CHECK((is_empty_text("Привет")) == false);
  CHECK((is_blank("Привет")) == false);
  CHECK((is_ascii("Привет")) == false);
  CHECK((is_alpha("ПРИВЕТ")) == true);
  CHECK((is_alnum("ПРИВЕТ")) == true);
  CHECK((is_digit("ПРИВЕТ")) == false);
  CHECK((is_upper("ПРИВЕТ")) == true);
  CHECK((is_lower("ПРИВЕТ")) == false);
  CHECK((is_space("ПРИВЕТ")) == false);
  CHECK((is_empty_text("ПРИВЕТ")) == false);
  CHECK((is_blank("ПРИВЕТ")) == false);
  CHECK((is_ascii("ПРИВЕТ")) == false);
  CHECK((is_alpha("日本語")) == true);
  CHECK((is_alnum("日本語")) == true);
  CHECK((is_digit("日本語")) == false);
  CHECK((is_upper("日本語")) == false);
  CHECK((is_lower("日本語")) == false);
  CHECK((is_space("日本語")) == false);
  CHECK((is_empty_text("日本語")) == false);
  CHECK((is_blank("日本語")) == false);
  CHECK((is_ascii("日本語")) == false);
  CHECK((is_alpha("abc!")) == false);
  CHECK((is_alnum("abc!")) == false);
  CHECK((is_digit("abc!")) == false);
  CHECK((is_upper("abc!")) == false);
  CHECK((is_lower("abc!")) == true);
  CHECK((is_space("abc!")) == false);
  CHECK((is_empty_text("abc!")) == false);
  CHECK((is_blank("abc!")) == false);
  CHECK((is_ascii("abc!")) == true);
  CHECK((is_alpha("1.5")) == false);
  CHECK((is_alnum("1.5")) == false);
  CHECK((is_digit("1.5")) == false);
  CHECK((is_upper("1.5")) == false);
  CHECK((is_lower("1.5")) == false);
  CHECK((is_space("1.5")) == false);
  CHECK((is_empty_text("1.5")) == false);
  CHECK((is_blank("1.5")) == false);
  CHECK((is_ascii("1.5")) == true);
  CHECK((is_alpha("_")) == false);
  CHECK((is_alnum("_")) == false);
  CHECK((is_digit("_")) == false);
  CHECK((is_upper("_")) == false);
  CHECK((is_lower("_")) == false);
  CHECK((is_space("_")) == false);
  CHECK((is_empty_text("_")) == false);
  CHECK((is_blank("_")) == false);
  CHECK((is_ascii("_")) == true);
  CHECK((is_alpha("a_b")) == false);
  CHECK((is_alnum("a_b")) == false);
  CHECK((is_digit("a_b")) == false);
  CHECK((is_upper("a_b")) == false);
  CHECK((is_lower("a_b")) == true);
  CHECK((is_space("a_b")) == false);
  CHECK((is_empty_text("a_b")) == false);
  CHECK((is_blank("a_b")) == false);
  CHECK((is_ascii("a_b")) == true);
  CHECK((is_alpha("ΑΒΓ")) == true);
  CHECK((is_alnum("ΑΒΓ")) == true);
  CHECK((is_digit("ΑΒΓ")) == false);
  CHECK((is_upper("ΑΒΓ")) == true);
  CHECK((is_lower("ΑΒΓ")) == false);
  CHECK((is_space("ΑΒΓ")) == false);
  CHECK((is_empty_text("ΑΒΓ")) == false);
  CHECK((is_blank("ΑΒΓ")) == false);
  CHECK((is_ascii("ΑΒΓ")) == false);
  CHECK((is_punct("!")) == true);
  CHECK((is_punct("!?.,;")) == true);
  CHECK((is_punct("a!")) == false);
  CHECK((is_punct("")) == false);
  CHECK(is_punct("!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~"));
  CHECK((is_hex_text("deadBEEF")) == true);
  CHECK((is_hex_text("0x1f")) == false);
  CHECK((is_hex_text("")) == false);
  CHECK((is_hex_text("12")) == true);
  CHECK((is_hex_text("g1")) == false);
  CHECK((is_identifier("abc")) == true);
  CHECK((is_identifier("_x1")) == true);
  CHECK((is_identifier("1x")) == false);
  CHECK((is_identifier("")) == false);
  CHECK((is_identifier("a-b")) == false);
  CHECK((is_identifier("A_B_9")) == true);
  CHECK((is_identifier("é")) == false);
  CHECK((is_palindrome_text("A man, a plan, a canal: Panama")) == true);
  CHECK((is_palindrome_text("hello")) == false);
  CHECK((is_palindrome_text("")) == true);
  CHECK((is_palindrome_text("Was it a car or a cat I saw?")) == true);
  CHECK((is_palindrome_text("été")) == true);
  CHECK((is_palindrome_text("ab")) == false);
  CHECK((is_palindrome_text("a")) == true);
  CHECK((is_palindrome_text("Madam")) == true);
  CHECK((is_anagram("listen", "silent")) == true);
  CHECK((is_anagram("Dormitory", "dirty room!")) == true);
  CHECK((is_anagram("abc", "abd")) == false);
  CHECK((is_anagram("", "")) == true);
  CHECK((is_anagram("a", "aa")) == false);
  CHECK((is_anagram("Éa", "aé")) == true);
  CHECK((is_valid_utf8("añ€😀")) == true);
  CHECK((is_valid_utf8("ab" "\xff" "c")) == false);
  CHECK((is_valid_utf8("\xc3")) == false);
  CHECK((is_valid_utf8("\xed\xa0\x80")) == false);
  CHECK((is_valid_utf8("\xc0\x80")) == false);
  CHECK((is_valid_utf8("")) == true);
}
TEST(cleaning_and_styles) {
  EQS(normalize_whitespace("  many   spaces\there\n"), "many spaces here");
  EQS(normalize_whitespace(""), "");
  EQS(normalize_whitespace("single"), "single");
  EQS(normalize_whitespace("\u00a0nb\u00a0\u00a0sp "), "nb sp");
  EQS(remove_accents("Crème Brûlée"), "Creme Brulee");
  EQS(remove_accents("Ångström"), "Angstrom");
  EQS(remove_accents("Straße"), "Strasse");
  EQS(remove_accents("Łódź ÆØ"), "Lodz AEO");
  EQS(remove_accents("naïve façade"), "naive facade");
  EQS(remove_accents("Ĳssel œuvre"), "IJssel oeuvre");
  EQS(remove_accents("Ñandú"), "Nandu");
  EQS(remove_accents("Ștefan Țepeș"), "Stefan Tepes");
  EQS(remove_accents("plain"), "plain");
  EQS(remove_accents("e\u0301a\u0308"), "ea");
  EQS(slugify("Hello, World!", "-"), "hello-world");
  EQS(slugify("  Crème  Brûlée -- 2024 ", "-"), "creme-brulee-2024");
  EQS(slugify("", "-"), "");
  EQS(slugify("---", "-"), "");
  EQS(slugify("a_b c", "_"), "a_b_c");
  EQS(slugify("Ünïcödé Tëxt", "-"), "unicode-text");
  EQS(slugify("日本語", "-"), "");
  EQS(slugify("x  y", ""), "xy");
  EQS(slugify("Hello, World!"), "hello-world");
  EQS(snake_case("hello world"), "hello_world");
  EQS(kebab_case("hello world"), "hello-world");
  EQS(camel_case("hello world"), "helloWorld");
  EQS(pascal_case("hello world"), "HelloWorld");
  EQS(constant_case("hello world"), "HELLO_WORLD");
  EQS(dot_case("hello world"), "hello.world");
  EQS(snake_case("HelloWorld"), "hello_world");
  EQS(kebab_case("HelloWorld"), "hello-world");
  EQS(camel_case("HelloWorld"), "helloWorld");
  EQS(pascal_case("HelloWorld"), "HelloWorld");
  EQS(constant_case("HelloWorld"), "HELLO_WORLD");
  EQS(dot_case("HelloWorld"), "hello.world");
  EQS(snake_case("helloWorld"), "hello_world");
  EQS(kebab_case("helloWorld"), "hello-world");
  EQS(camel_case("helloWorld"), "helloWorld");
  EQS(pascal_case("helloWorld"), "HelloWorld");
  EQS(constant_case("helloWorld"), "HELLO_WORLD");
  EQS(dot_case("helloWorld"), "hello.world");
  EQS(snake_case("HTTPServerError"), "http_server_error");
  EQS(kebab_case("HTTPServerError"), "http-server-error");
  EQS(camel_case("HTTPServerError"), "httpServerError");
  EQS(pascal_case("HTTPServerError"), "HttpServerError");
  EQS(constant_case("HTTPServerError"), "HTTP_SERVER_ERROR");
  EQS(dot_case("HTTPServerError"), "http.server.error");
  EQS(snake_case("snake_case_name"), "snake_case_name");
  EQS(kebab_case("snake_case_name"), "snake-case-name");
  EQS(camel_case("snake_case_name"), "snakeCaseName");
  EQS(pascal_case("snake_case_name"), "SnakeCaseName");
  EQS(constant_case("snake_case_name"), "SNAKE_CASE_NAME");
  EQS(dot_case("snake_case_name"), "snake.case.name");
  EQS(snake_case("kebab-case-name"), "kebab_case_name");
  EQS(kebab_case("kebab-case-name"), "kebab-case-name");
  EQS(camel_case("kebab-case-name"), "kebabCaseName");
  EQS(pascal_case("kebab-case-name"), "KebabCaseName");
  EQS(constant_case("kebab-case-name"), "KEBAB_CASE_NAME");
  EQS(dot_case("kebab-case-name"), "kebab.case.name");
  EQS(snake_case("  Mixed--separators__here "), "mixed_separators_here");
  EQS(kebab_case("  Mixed--separators__here "), "mixed-separators-here");
  EQS(camel_case("  Mixed--separators__here "), "mixedSeparatorsHere");
  EQS(pascal_case("  Mixed--separators__here "), "MixedSeparatorsHere");
  EQS(constant_case("  Mixed--separators__here "), "MIXED_SEPARATORS_HERE");
  EQS(dot_case("  Mixed--separators__here "), "mixed.separators.here");
  EQS(snake_case("version2Beta"), "version2_beta");
  EQS(kebab_case("version2Beta"), "version2-beta");
  EQS(camel_case("version2Beta"), "version2Beta");
  EQS(pascal_case("version2Beta"), "Version2Beta");
  EQS(constant_case("version2Beta"), "VERSION2_BETA");
  EQS(dot_case("version2Beta"), "version2.beta");
  EQS(snake_case("abc123def"), "abc123def");
  EQS(kebab_case("abc123def"), "abc123def");
  EQS(camel_case("abc123def"), "abc123def");
  EQS(pascal_case("abc123def"), "Abc123def");
  EQS(constant_case("abc123def"), "ABC123DEF");
  EQS(dot_case("abc123def"), "abc123def");
  EQS(snake_case(""), "");
  EQS(kebab_case(""), "");
  EQS(camel_case(""), "");
  EQS(pascal_case(""), "");
  EQS(constant_case(""), "");
  EQS(dot_case(""), "");
  EQS(snake_case("ÉcoleNormale"), "école_normale");
  EQS(kebab_case("ÉcoleNormale"), "école-normale");
  EQS(camel_case("ÉcoleNormale"), "écoleNormale");
  EQS(pascal_case("ÉcoleNormale"), "ÉcoleNormale");
  EQS(constant_case("ÉcoleNormale"), "ÉCOLE_NORMALE");
  EQS(dot_case("ÉcoleNormale"), "école.normale");
  EQS(snake_case("a"), "a");
  EQS(kebab_case("a"), "a");
  EQS(camel_case("a"), "a");
  EQS(pascal_case("a"), "A");
  EQS(constant_case("a"), "A");
  EQS(dot_case("a"), "a");
  EQS(snake_case("XMLHttpRequest"), "xml_http_request");
  EQS(kebab_case("XMLHttpRequest"), "xml-http-request");
  EQS(camel_case("XMLHttpRequest"), "xmlHttpRequest");
  EQS(pascal_case("XMLHttpRequest"), "XmlHttpRequest");
  EQS(constant_case("XMLHttpRequest"), "XML_HTTP_REQUEST");
  EQS(dot_case("XMLHttpRequest"), "xml.http.request");
}
TEST(compare_codes_escapes) {
  EQI(compare_text("a", "b"), -1);
  EQI(compare_text("b", "a"), 1);
  EQI(compare_text("a", "a"), 0);
  EQI(compare_text("", "a"), -1);
  EQI(compare_text("abc", "abd"), -1);
  EQI(compare_text("abc", "ab"), 1);
  EQI(compare_text("é", "z"), 1);
  EQI(compare_text("Z", "a"), -1);
  EQI(compare_text("日", "本"), -1);
  EQI(compare_ignore_case("ABC", "abc"), 0);
  CHECK((equals_ignore_case("ABC", "abc")) == true);
  EQI(compare_ignore_case("Abc", "abd"), -1);
  CHECK((equals_ignore_case("Abc", "abd")) == false);
  EQI(compare_ignore_case("b", "A"), 1);
  CHECK((equals_ignore_case("b", "A")) == false);
  EQI(compare_ignore_case("É", "é"), 0);
  CHECK((equals_ignore_case("É", "é")) == true);
  EQI(compare_ignore_case("", ""), 0);
  CHECK((equals_ignore_case("", "")) == true);
  EQI(compare_ignore_case("a", ""), 1);
  CHECK((equals_ignore_case("a", "")) == false);
  EQI(compare_ignore_case("Привет", "ПРИВЕТ"), 0);
  CHECK((equals_ignore_case("Привет", "ПРИВЕТ")) == true);
  EQI(natural_compare("file2", "file10"), -1);
  EQI(natural_compare("file2", "file10", true), -1);
  EQI(natural_compare("file10", "file2"), 1);
  EQI(natural_compare("file10", "file2", true), 1);
  EQI(natural_compare("a1b2", "a1b10"), -1);
  EQI(natural_compare("a1b2", "a1b10", true), -1);
  EQI(natural_compare("img12", "img12"), 0);
  EQI(natural_compare("img12", "img12", true), 0);
  EQI(natural_compare("x", "x1"), -1);
  EQI(natural_compare("x", "x1", true), -1);
  EQI(natural_compare("a01", "a1"), -1);
  EQI(natural_compare("a01", "a1", true), -1);
  EQI(natural_compare("Item 3", "item 20"), -1);
  EQI(natural_compare("Item 3", "item 20", true), -1);
  EQI(natural_compare("v1.9", "v1.10"), -1);
  EQI(natural_compare("v1.9", "v1.10", true), -1);
  EQI(natural_compare("", "a"), -1);
  EQI(natural_compare("", "a", true), -1);
  EQI(natural_compare("abc", "abd"), -1);
  EQI(natural_compare("abc", "abd", true), -1);
  EQI(char_code("A"), 65);
  EQI(char_code("é"), 233);
  EQI(char_code("😀"), 128512);
  EQI(char_code(""), -1);
  EQI(char_code("\xff"), -1);
  EQS(char_from_code(65), "A");
  EQS(char_from_code(233), "é");
  EQS(char_from_code(128512), "😀");
  EQS(char_from_code(-1), "");
  EQS(char_from_code(55296), "");
  EQS(char_from_code(1114112), "");
  EQS(escape_html("<a href=\"x\">Tom & 'Jerry'</a>"), "&lt;a href=&quot;x&quot;&gt;Tom &amp; &#39;Jerry&#39;&lt;/a&gt;");
  EQS(unescape_html("&lt;b&gt;Tom &amp; &quot;J&quot; &#39;x&#39; &#x41;&#66; &apos;"), "<b>Tom & \"J\" 'x' AB '");
  EQS(unescape_html("a &unknown; b &amp c &#; &#xZZ;"), "a &unknown; b &amp c &#; &#xZZ;");
  EQS(unescape_html("&amp;lt;"), "&lt;");
}
TEST(text_lists) {
  EQV(upper_texts((VS{"a", "bé", ""})), (VS{"A", "BÉ", ""}));
  EQV(lower_texts((VS{"A", "BÉ"})), (VS{"a", "bé"}));
  EQV(trim_texts((VS{" a ", "b  ", ""})), (VS{"a", "b", ""}));
  EQV(replace_texts((VS{"a-b", "c", "--"}), "-", "+"), (VS{"a+b", "c", "++"}));
  EQV(filter_texts_containing((VS{"apple", "banana", "grape", "kiwi"}), "ap"), (VS{"apple", "grape"}));
  { auto v = text_lengths(VS{"a", "éé", ""}); CHECK(v.size() == 3 && v[0] == 1 && v[1] == 2 && v[2] == 0); }
  { auto v = contains_flags(VS{"apple", "kiwi", "pineapple"}, "apple"); CHECK(v.size() == 3 && v[0] == 1 && v[1] == 0 && v[2] == 1); }
  { auto v = starts_with_flags(VS{"apple", "kiwi", "apricot"}, "ap"); CHECK(v.size() == 3 && v[0] == 1 && v[1] == 0 && v[2] == 1); }
  { auto v = upper_texts(VS{}); CHECK(v.empty()); }
}
TEST(invalid_utf8_robustness) {
  const std::string bad = std::string("a") + "\xff" + "b" + "\xc3" + "c" + "\xe2\x82" + "d";
  CHECK(text_length(bad) == 8);
  CHECK(byte_length(bad) == 8);
  CHECK(upper(bad) == "A\xff" "B\xc3" "C\xe2\x82" "D");
  CHECK(lower("A\xff" "B") == "a\xff" "b");
  CHECK(reverse_text("ab\xff") == "\xff" "ba");
  CHECK(trim(" \xff ") == "\xff");
  CHECK(left_chars(bad, 3) == "a\xff" "b");
  CHECK(split_chars("a\xff" "b").size() == 3);
  CHECK(!is_alpha("a\xff"));
  CHECK(remove_accents("\xff" "e\xcc") == "\xff" "e\xcc");
  CHECK(slugify("a\xff" "b") == "a-b");
  CHECK(snake_case("a\xff" "B") == "a_b");
  CHECK(!is_valid_utf8(bad));
  CHECK(char_code("\xc3") == -1);
  CHECK(find(bad, "c") == 4);
  CHECK(substr(bad, 2, 3) == "b\xc3" "c");
  CHECK(pad_left("\xff", 3, "-") == "--\xff");
  CHECK_NAN(to_number("\xff"));
}
TEST(parse_numbers) {
  CHECK_NEAR(to_number("3.14"), 3.14, 1e-12);
  CHECK_NEAR(to_number(" 42 "), 42.0, 1e-12);
  CHECK_NEAR(to_number("-1e3"), -1000.0, 1e-12);
  CHECK_NEAR(to_number("+.5"), 0.5, 1e-12);
  CHECK_NEAR(to_number("5."), 5.0, 1e-12);
  CHECK_NAN(to_number("1_000"));
  CHECK_NAN(to_number("0x10"));
  CHECK_NAN(to_number(""));
  CHECK_NAN(to_number("abc"));
  CHECK_NAN(to_number("1,5"));
  CHECK((to_number("inf")) == scrub::Inf);
  CHECK((to_number("-Infinity")) == -scrub::Inf);
  CHECK_NAN(to_number("nan"));
  CHECK_NAN(to_number("1e"));
  CHECK_NAN(to_number("."));
  CHECK_NAN(to_number("-"));
  CHECK((to_number("1e999")) == scrub::Inf);
  CHECK_NAN(to_number("12abc"));
  CHECK_NAN(to_number("1 2"));
  CHECK_NEAR(to_number("\t7.25\n"), 7.25, 1e-12);
  CHECK_NEAR(to_number("1E-2"), 0.01, 1e-12);
  CHECK_NEAR(to_number("007"), 7.0, 1e-12);
  CHECK_NEAR(to_number("-0"), -0.0, 1e-12);
  CHECK_NAN(to_number("1.5.2"));
  CHECK_NEAR(to_number_or("x", -1), -1.0, 1e-12);
  CHECK_NEAR(to_number_or("2.5", -1), 2.5, 1e-12);
  CHECK(to_int("42") == 42LL);
  CHECK(to_int("-7") == -7LL);
  CHECK(to_int("+5") == 5LL);
  CHECK(to_int(" 12 ") == 12LL);
  CHECK(to_int("9223372036854775807") == 9223372036854775807LL);
  CHECK(to_int("-9223372036854775808") == (-9223372036854775807LL - 1));
  CHECK(to_int("9223372036854775808") == (-9223372036854775807LL - 1));
  CHECK(to_int("-9223372036854775809") == (-9223372036854775807LL - 1));
  CHECK(to_int("3.5") == (-9223372036854775807LL - 1));
  CHECK(to_int("") == (-9223372036854775807LL - 1));
  CHECK(to_int("1e3") == (-9223372036854775807LL - 1));
  CHECK(to_int("--1") == (-9223372036854775807LL - 1));
  CHECK(to_int("+") == (-9223372036854775807LL - 1));
  CHECK(to_int("0012") == 12LL);
  CHECK(to_int("12a") == (-9223372036854775807LL - 1));
  EQI(to_int_or("x", 7), 7);
  EQI(to_int_or("12", 7), 12);
  EQI(to_int_or("1.5", -1), -1);
  CHECK((is_numeric("1.5")) == true);
  CHECK((is_numeric("-2")) == true);
  CHECK((is_numeric("1e5")) == true);
  CHECK((is_numeric("abc")) == false);
  CHECK((is_numeric("")) == false);
  CHECK((is_numeric("inf")) == false);
  CHECK((is_numeric("nan")) == false);
  CHECK((is_numeric(" 3 ")) == true);
  CHECK((is_numeric("1,000")) == false);
  CHECK((is_integer_text("12")) == true);
  CHECK((is_integer_text("-0")) == true);
  CHECK((is_integer_text("1.0")) == false);
  CHECK((is_integer_text("")) == false);
  CHECK((is_integer_text("+3")) == true);
  CHECK((is_integer_text(" 4 ")) == true);
  CHECK((is_integer_text("1e3")) == false);
  CHECK_NEAR(parse_number("$1,234.50"), 1234.5, 1e-12);
  CHECK_NEAR(parse_number("1,234,567"), 1234567.0, 1e-12);
  CHECK_NEAR(parse_number("(1,234)"), -1234.0, 1e-12);
  CHECK_NEAR(parse_number("12%"), 0.12, 1e-12);
  CHECK_NEAR(parse_number("-12.5%"), -0.125, 1e-12);
  CHECK_NEAR(parse_number("1 234.5"), 1234.5, 1e-12);
  CHECK_NEAR(parse_number("12-"), -12.0, 1e-12);
  CHECK_NAN(parse_number("1,23"));
  CHECK_NAN(parse_number("1,2345"));
  CHECK_NAN(parse_number("12,34,567"));
  CHECK_NAN(parse_number("abc"));
  CHECK_NAN(parse_number("$"));
  CHECK_NAN(parse_number(""));
  CHECK_NEAR(parse_number("1.5e3"), 1500.0, 1e-12);
  CHECK_NAN(parse_number("--5"));
  CHECK_NEAR(parse_number("  €5.5 "), 5.5, 1e-12);
  CHECK_NEAR(parse_number("5 %"), 0.05, 1e-12);
  CHECK_NEAR(parse_number("+7"), 7.0, 1e-12);
  CHECK_NEAR(parse_number("1,000.5"), 1000.5, 1e-12);
  CHECK_NEAR(parse_number(".5"), 0.5, 1e-12);
  CHECK_NEAR(parse_number("$.99"), 0.99, 1e-12);
  CHECK_NAN(parse_number("100%%"));
  CHECK_NEAR(parse_number("£5"), 5.0, 1e-12);
  CHECK_NEAR(parse_number("− 3"), -3.0, 1e-12);
  CHECK_NAN(parse_number("1,000,"));
  CHECK_NEAR(parse_number("(5%)"), -0.05, 1e-12);
  CHECK_NEAR(parse_number("$-5"), -5.0, 1e-12);
  CHECK_NEAR(parse_number("-$5"), -5.0, 1e-12);
  CHECK_NAN(parse_number("1.234.567"));
  CHECK_NAN(parse_number("12 34"));
  CHECK_NEAR(parse_number("1'000"), 1000.0, 1e-12);
  CHECK_NEAR(parse_number("1_000"), 1000.0, 1e-12);
  CHECK_NEAR(parse_number("3."), 3.0, 1e-12);
  CHECK_NAN(parse_number("x1"));
  CHECK_NAN(parse_number("1x"));
  CHECK_NEAR(parse_number("12,000%"), 120.0, 1e-12);
  CHECK_NEAR(parse_number_eu("1.234,56"), 1234.56, 1e-12);
  CHECK_NEAR(parse_number_eu("€1.234,56"), 1234.56, 1e-12);
  CHECK_NEAR(parse_number_eu("12,5%"), 0.125, 1e-12);
  CHECK_NEAR(parse_number_eu("1 234,5"), 1234.5, 1e-12);
  CHECK_NEAR(parse_number_eu("1.234"), 1234.0, 1e-12);
  CHECK_NEAR(parse_number_eu("1,5"), 1.5, 1e-12);
  CHECK_NAN(parse_number_eu("1.23"));
  CHECK_NEAR(parse_number_eu("-3,25"), -3.25, 1e-12);
  CHECK_NEAR(parse_number_eu("(1.000)"), -1000.0, 1e-12);
  CHECK_NAN(parse_number_eu(""));
  CHECK_NAN(parse_number_eu("abc"));
  CHECK_NEAR(parse_number_eu("1.234.567,8"), 1234567.8, 1e-12);
  CHECK_NAN(parse_number_eu("1,2,3"));
  CHECK_NEAR(parse_short_number("1.5M"), 1500000.0, 1e-12);
  CHECK_NEAR(parse_short_number("2k"), 2000.0, 1e-12);
  CHECK_NEAR(parse_short_number("$3B"), 3000000000.0, 1e-12);
  CHECK_NEAR(parse_short_number("10"), 10.0, 1e-12);
  CHECK_NEAR(parse_short_number("1,200K"), 1200000.0, 1e-12);
  CHECK_NAN(parse_short_number("abc"));
  CHECK_NEAR(parse_short_number("1.2T"), 1200000000000.0, 1e-12);
  CHECK_NAN(parse_short_number("5x"));
  CHECK_NAN(parse_short_number(""));
  CHECK_NEAR(parse_short_number("-2.5k"), -2500.0, 1e-12);
  CHECK_NAN(parse_short_number("k"));
  CHECK_NEAR(parse_short_number(" 7 m "), 7000000.0, 1e-12);
  { auto v = to_numbers(VS{"1", "x", "2.5", ""}); CHECK(v.size() == 4); CHECK_NEAR(v[0], 1.0, 1e-15); CHECK_NAN(v[1]); CHECK_NEAR(v[2], 2.5, 1e-15); CHECK_NAN(v[3]); }
  { auto v = parse_numbers(VS{"$1,000", "5%", "n/a"}); CHECK(v.size() == 3); CHECK_NEAR(v[0], 1000.0, 1e-15); CHECK_NEAR(v[1], 0.05, 1e-15); CHECK_NAN(v[2]); }
  CHECK(to_numbers(VS{}).empty());
}
TEST(extract_numbers) {
  CHECK_NEAR(extract_number("Total: 1,234.50 USD"), 1234.5, 1e-12);
  CHECK_NAN(extract_number("abc"));
  CHECK_NEAR(extract_number("temp -3.5C"), -3.5, 1e-12);
  CHECK_NEAR(extract_number("x=-5"), -5.0, 1e-12);
  CHECK_NEAR(extract_number("a-5"), 5.0, 1e-12);
  CHECK_NAN(extract_number(""));
  CHECK_NEAR(extract_number("10%"), 10.0, 1e-12);
  CHECK_NEAR(extract_number("room 42b"), 42.0, 1e-12);
  CHECK_NEAR(extract_number("+7"), 7.0, 1e-12);
  CHECK_NEAR(extract_number("1e3"), 1000.0, 1e-12);
  CHECK_NEAR(extract_number("(2.5)"), 2.5, 1e-12);
  { auto v = extract_all_numbers("2024-03-15"); CHECK(v.size() == 3); if (v.size() > 0) CHECK_NEAR(v[0], 2024.0, 1e-12); if (v.size() > 1) CHECK_NEAR(v[1], 3.0, 1e-12); if (v.size() > 2) CHECK_NEAR(v[2], 15.0, 1e-12); }
  { auto v = extract_all_numbers("1e3 and 2E-2"); CHECK(v.size() == 2); if (v.size() > 0) CHECK_NEAR(v[0], 1000.0, 1e-12); if (v.size() > 1) CHECK_NEAR(v[1], 0.02, 1e-12); }
  { auto v = extract_all_numbers(".5 and 5."); CHECK(v.size() == 2); if (v.size() > 0) CHECK_NEAR(v[0], 0.5, 1e-12); if (v.size() > 1) CHECK_NEAR(v[1], 5.0, 1e-12); }
  { auto v = extract_all_numbers("1,2345"); CHECK(v.size() == 2); if (v.size() > 0) CHECK_NEAR(v[0], 1.0, 1e-12); if (v.size() > 1) CHECK_NEAR(v[1], 2345.0, 1e-12); }
  { auto v = extract_all_numbers("price: $1,000,000"); CHECK(v.size() == 1); if (v.size() > 0) CHECK_NEAR(v[0], 1000000.0, 1e-12); }
  { auto v = extract_all_numbers("+7 -8"); CHECK(v.size() == 2); if (v.size() > 0) CHECK_NEAR(v[0], 7.0, 1e-12); if (v.size() > 1) CHECK_NEAR(v[1], -8.0, 1e-12); }
  { auto v = extract_all_numbers(""); CHECK(v.size() == 0); }
  { auto v = extract_all_numbers("no digits"); CHECK(v.size() == 0); }
  { auto v = extract_all_numbers("3 apples, 12 pears and 0.5 kg"); CHECK(v.size() == 3); if (v.size() > 0) CHECK_NEAR(v[0], 3.0, 1e-12); if (v.size() > 1) CHECK_NEAR(v[1], 12.0, 1e-12); if (v.size() > 2) CHECK_NEAR(v[2], 0.5, 1e-12); }
  { auto v = extract_all_numbers("1,234,567.89 and 12,34"); CHECK(v.size() == 3); if (v.size() > 0) CHECK_NEAR(v[0], 1234567.89, 1e-12); if (v.size() > 1) CHECK_NEAR(v[1], 12.0, 1e-12); if (v.size() > 2) CHECK_NEAR(v[2], 34.0, 1e-12); }
  { auto v = extract_all_numbers("x-1 y -2"); CHECK(v.size() == 2); if (v.size() > 0) CHECK_NEAR(v[0], 1.0, 1e-12); if (v.size() > 1) CHECK_NEAR(v[1], -2.0, 1e-12); }
  { auto v = extract_all_numbers("a1b2c3"); CHECK(v.size() == 3); if (v.size() > 0) CHECK_NEAR(v[0], 1.0, 1e-12); if (v.size() > 1) CHECK_NEAR(v[1], 2.0, 1e-12); if (v.size() > 2) CHECK_NEAR(v[2], 3.0, 1e-12); }
  { auto v = extract_all_numbers("100-200"); CHECK(v.size() == 2); if (v.size() > 0) CHECK_NEAR(v[0], 100.0, 1e-12); if (v.size() > 1) CHECK_NEAR(v[1], 200.0, 1e-12); }
  { auto v = extract_all_numbers("e5 2e"); CHECK(v.size() == 2); if (v.size() > 0) CHECK_NEAR(v[0], 5.0, 1e-12); if (v.size() > 1) CHECK_NEAR(v[1], 2.0, 1e-12); }
}
TEST(formatting) {
  EQS(to_text(3.14159), "3.14159");
  EQS(to_text(100.0), "100");
  EQS(to_text(-0.5), "-0.5");
  EQS(to_text(1e-07), "1e-7");
  EQS(to_text(123456789.123), "123456789.123");
  EQS(to_text(0.30000000000000004), "0.30000000000000004");
  EQS(to_text(0.3333333333333333), "0.3333333333333333");
  EQS(to_text(2.5e-05), "2.5e-5");
  EQS(to_text(1234.5), "1234.5");
  EQS(to_text(-17.0), "-17");
  EQS(to_text(0.0001), "0.0001");
  EQS(to_text(100000000000000.0), "100000000000000");
  EQS(to_text(123456789.0), "123456789");
  EQS(to_text(1.7976931348623157e+308), "1.7976931348623157e308");
  EQS(to_text(0.5), "0.5");
  EQS(to_text(7.0), "7");
  EQS(to_text(-0.0), "0");
  EQS(to_text(3.14159, 2), "3.14");
  EQS(to_text(2.5, 0), "2");
  EQS(to_text(3.5, 0), "4");
  EQS(to_text(-0.001, 2), "0.00");
  EQS(to_text(1e+21, 2), "1000000000000000000000.00");
  EQS(to_text(1234567.891, 3), "1234567.891");
  EQS(to_text(0.125, 2), "0.12");
  EQS(to_text(0.375, 2), "0.38");
  EQS(to_text(-2.5, 0), "-2");
  EQS(to_text(1.005, 2), "1.00");
  EQS(to_text(99.995, 2), "100.00");
  EQS(to_text(7.0, 3), "7.000");
  EQS(to_text(-1.25, 1), "-1.2");
  EQS(to_text(scrub::NaN), "nan");
  EQS(to_text(scrub::Inf), "inf");
  EQS(to_text(-scrub::Inf), "-inf");
  EQS(to_text(1.5, 31), "");
  EQS(to_text(1.5, -2), "");
  EQS(int_to_text(-12345), "-12345");
  EQS(int_to_text(0), "0");
  EQS(format_number(1234567.891, 0), "1,234,568");
  EQS(format_number(1234567.891, 2), "1,234,567.89");
  EQS(format_number(1234567.891, 3), "1,234,567.891");
  EQS(format_number(1234567.891), "1,234,567.89");
  EQS(format_number(0, 0), "0");
  EQS(format_number(0, 2), "0.00");
  EQS(format_number(0, 3), "0.000");
  EQS(format_number(0), "0.00");
  EQS(format_number(-1234.5, 0), "-1,234");
  EQS(format_number(-1234.5, 2), "-1,234.50");
  EQS(format_number(-1234.5, 3), "-1,234.500");
  EQS(format_number(-1234.5), "-1,234.50");
  EQS(format_number(999.999, 0), "1,000");
  EQS(format_number(999.999, 2), "1,000.00");
  EQS(format_number(999.999, 3), "999.999");
  EQS(format_number(999.999), "1,000.00");
  EQS(format_number(0.5, 0), "0");
  EQS(format_number(0.5, 2), "0.50");
  EQS(format_number(0.5, 3), "0.500");
  EQS(format_number(0.5), "0.50");
  EQS(format_number(-0.001, 0), "0");
  EQS(format_number(-0.001, 2), "0.00");
  EQS(format_number(-0.001, 3), "-0.001");
  EQS(format_number(-0.001), "0.00");
  EQS(format_number(1000000000000.0, 0), "1,000,000,000,000");
  EQS(format_number(1000000000000.0, 2), "1,000,000,000,000.00");
  EQS(format_number(1000000000000.0, 3), "1,000,000,000,000.000");
  EQS(format_number(1000000000000.0), "1,000,000,000,000.00");
  EQS(format_number(12345678, 0), "12,345,678");
  EQS(format_number(12345678, 2), "12,345,678.00");
  EQS(format_number(12345678, 3), "12,345,678.000");
  EQS(format_number(12345678), "12,345,678.00");
  EQS(format_number(-999999.5, 0), "-1,000,000");
  EQS(format_number(-999999.5, 2), "-999,999.50");
  EQS(format_number(-999999.5, 3), "-999,999.500");
  EQS(format_number(-999999.5), "-999,999.50");
  EQS(format_number(123, 0), "123");
  EQS(format_number(123, 2), "123.00");
  EQS(format_number(123, 3), "123.000");
  EQS(format_number(123), "123.00");
  EQS(format_number(1e-09, 0), "0");
  EQS(format_number(1e-09, 2), "0.00");
  EQS(format_number(1e-09, 3), "0.000");
  EQS(format_number(1e-09), "0.00");
  EQS(format_number_sep(1234567.891, 2, ".", ","), "1.234.567,89");
  EQS(format_number_sep(-1234567.891, 0, " ", "."), "-1 234 568");
  EQS(format_number_sep(1234.5, 1, "'", "."), "1'234.5");
  EQS(format_number_sep(1234.5, 1, "", ","), "1234,5");
  EQS(format_number(scrub::NaN), "nan");
  EQS(format_number(scrub::Inf), "inf");
  EQS(format_number(1.5, 40), "");
  EQS(format_number(1.5, -3), "");
  EQS(format_percent(0.1234, 0), "12%");
  EQS(format_percent(0.1234, 1), "12.3%");
  EQS(format_percent(0.1234, 2), "12.34%");
  EQS(format_percent(0.5, 0), "50%");
  EQS(format_percent(0.5, 1), "50.0%");
  EQS(format_percent(0.5, 2), "50.00%");
  EQS(format_percent(-0.0456, 0), "-5%");
  EQS(format_percent(-0.0456, 1), "-4.6%");
  EQS(format_percent(-0.0456, 2), "-4.56%");
  EQS(format_percent(1.5, 0), "150%");
  EQS(format_percent(1.5, 1), "150.0%");
  EQS(format_percent(1.5, 2), "150.00%");
  EQS(format_percent(12.345, 0), "1,234%");
  EQS(format_percent(12.345, 1), "1,234.5%");
  EQS(format_percent(12.345, 2), "1,234.50%");
  EQS(format_percent(0.0, 0), "0%");
  EQS(format_percent(0.0, 1), "0.0%");
  EQS(format_percent(0.0, 2), "0.00%");
  EQS(format_percent(4e-05, 0), "0%");
  EQS(format_percent(4e-05, 1), "0.0%");
  EQS(format_percent(4e-05, 2), "0.00%");
  EQS(format_percent(0.256), "25.6%");
  EQS(format_percent(scrub::NaN), "nan");
  EQS(format_money(1234.5, 2, "$"), "$1,234.50");
  EQS(format_money(-1234.5, 2, "$"), "-$1,234.50");
  EQS(format_money(0.0, 2, "$"), "$0.00");
  EQS(format_money(-0.001, 2, "$"), "$0.00");
  EQS(format_money(1234567.0, 0, "€"), "€1,234,567");
  EQS(format_money(-99.999, 2, "£"), "-£100.00");
  EQS(format_money(5.0, 2, "USD "), "USD 5.00");
  EQS(format_money(12.5, 1, ""), "12.5");
  EQS(format_money(1234.5), "$1,234.50");
  EQS(format_money(-0.5), "-$0.50");
  EQS(format_money(scrub::Inf), "inf");
  EQS(format_scientific(1234.5678, 3), "1.235e3");
  EQS(format_scientific(0.000123, 2), "1.23e-4");
  EQS(format_scientific(-98765.4321, 1), "-9.9e4");
  EQS(format_scientific(0.0, 3), "0.000e0");
  EQS(format_scientific(1e+100, 2), "1.00e100");
  EQS(format_scientific(5.0, 0), "5e0");
  EQS(format_scientific(123456789.0, 4), "1.2346e8");
  EQS(format_scientific(1234.5678), "1.235e3");
  EQS(format_scientific(scrub::NaN), "nan");
  EQS(format_scientific(1, -1), "");
  EQS(format_bytes(0.0), "0 B");
  EQS(format_bytes(0.0, 2), "0 B");
  EQS(format_bytes(1.0), "1 B");
  EQS(format_bytes(1.0, 2), "1 B");
  EQS(format_bytes(1023.0), "1023 B");
  EQS(format_bytes(1023.0, 2), "1023 B");
  EQS(format_bytes(1024.0), "1.0 KiB");
  EQS(format_bytes(1024.0, 2), "1.00 KiB");
  EQS(format_bytes(1536.0), "1.5 KiB");
  EQS(format_bytes(1536.0, 2), "1.50 KiB");
  EQS(format_bytes(1048576.0), "1.0 MiB");
  EQS(format_bytes(1048576.0, 2), "1.00 MiB");
  EQS(format_bytes(123456789.0), "117.7 MiB");
  EQS(format_bytes(123456789.0, 2), "117.74 MiB");
  EQS(format_bytes(5000000000000.0), "4.5 TiB");
  EQS(format_bytes(5000000000000.0, 2), "4.55 TiB");
  EQS(format_bytes(-2048.0), "-2.0 KiB");
  EQS(format_bytes(-2048.0, 2), "-2.00 KiB");
  EQS(format_bytes(1.152921504606847e+18), "1.0 EiB");
  EQS(format_bytes(1.152921504606847e+18, 2), "1.00 EiB");
  EQS(format_bytes(1023.9), "1024 B");
  EQS(format_bytes(1023.9, 2), "1024 B");
  EQS(format_compact(999.0, 1), "999");
  EQS(format_compact(1234.0, 1), "1.2K");
  EQS(format_compact(1500000.0, 1), "1.5M");
  EQS(format_compact(2000000000.0, 1), "2B");
  EQS(format_compact(1000000000000.0, 1), "1T");
  EQS(format_compact(999999.0, 1), "1M");
  EQS(format_compact(-1234.0, 1), "-1.2K");
  EQS(format_compact(0.0, 1), "0");
  EQS(format_compact(12.345, 1), "12.3");
  EQS(format_compact(0.04, 1), "0");
  EQS(format_compact(1234.0, 2), "1.23K");
  EQS(format_compact(1234.0, 0), "1K");
  EQS(format_compact(999.96, 1), "1K");
  EQS(format_compact(2500000000000000.0, 1), "2500T");
  EQS(format_compact(-0.04, 1), "0");
  EQS(format_compact(1000.0, 1), "1K");
  EQS(format_compact(15000.0, 1), "15K");
  EQS(format_compact(1234567), "1.2M");
  EQS(format_compact(scrub::NaN), "nan");
}
TEST(numerals) {
  EQS(ordinal_suffix(0), "th");
  EQS(ordinal(0), "0th");
  EQS(ordinal_suffix(1), "st");
  EQS(ordinal(1), "1st");
  EQS(ordinal_suffix(2), "nd");
  EQS(ordinal(2), "2nd");
  EQS(ordinal_suffix(3), "rd");
  EQS(ordinal(3), "3rd");
  EQS(ordinal_suffix(4), "th");
  EQS(ordinal(4), "4th");
  EQS(ordinal_suffix(11), "th");
  EQS(ordinal(11), "11th");
  EQS(ordinal_suffix(12), "th");
  EQS(ordinal(12), "12th");
  EQS(ordinal_suffix(13), "th");
  EQS(ordinal(13), "13th");
  EQS(ordinal_suffix(14), "th");
  EQS(ordinal(14), "14th");
  EQS(ordinal_suffix(21), "st");
  EQS(ordinal(21), "21st");
  EQS(ordinal_suffix(22), "nd");
  EQS(ordinal(22), "22nd");
  EQS(ordinal_suffix(23), "rd");
  EQS(ordinal(23), "23rd");
  EQS(ordinal_suffix(101), "st");
  EQS(ordinal(101), "101st");
  EQS(ordinal_suffix(111), "th");
  EQS(ordinal(111), "111th");
  EQS(ordinal_suffix(112), "th");
  EQS(ordinal(112), "112th");
  EQS(ordinal_suffix(113), "th");
  EQS(ordinal(113), "113th");
  EQS(ordinal_suffix(1000), "th");
  EQS(ordinal(1000), "1000th");
  EQS(ordinal_suffix(-1), "st");
  EQS(ordinal(-1), "-1st");
  EQS(ordinal_suffix(-11), "th");
  EQS(ordinal(-11), "-11th");
  EQS(ordinal_suffix(-22), "nd");
  EQS(ordinal(-22), "-22nd");
  EQS(ordinal_suffix(1000001), "st");
  EQS(ordinal(1000001), "1000001st");
  EQS(number_to_words(0LL), "zero");
  EQS(ordinal_words(0LL), "zeroth");
  EQS(number_to_words(1LL), "one");
  EQS(ordinal_words(1LL), "first");
  EQS(number_to_words(7LL), "seven");
  EQS(ordinal_words(7LL), "seventh");
  EQS(number_to_words(10LL), "ten");
  EQS(ordinal_words(10LL), "tenth");
  EQS(number_to_words(11LL), "eleven");
  EQS(ordinal_words(11LL), "eleventh");
  EQS(number_to_words(13LL), "thirteen");
  EQS(ordinal_words(13LL), "thirteenth");
  EQS(number_to_words(19LL), "nineteen");
  EQS(ordinal_words(19LL), "nineteenth");
  EQS(number_to_words(20LL), "twenty");
  EQS(ordinal_words(20LL), "twentieth");
  EQS(number_to_words(21LL), "twenty-one");
  EQS(ordinal_words(21LL), "twenty-first");
  EQS(number_to_words(40LL), "forty");
  EQS(ordinal_words(40LL), "fortieth");
  EQS(number_to_words(99LL), "ninety-nine");
  EQS(ordinal_words(99LL), "ninety-ninth");
  EQS(number_to_words(100LL), "one hundred");
  EQS(ordinal_words(100LL), "one hundredth");
  EQS(number_to_words(101LL), "one hundred one");
  EQS(ordinal_words(101LL), "one hundred first");
  EQS(number_to_words(110LL), "one hundred ten");
  EQS(ordinal_words(110LL), "one hundred tenth");
  EQS(number_to_words(115LL), "one hundred fifteen");
  EQS(ordinal_words(115LL), "one hundred fifteenth");
  EQS(number_to_words(999LL), "nine hundred ninety-nine");
  EQS(ordinal_words(999LL), "nine hundred ninety-ninth");
  EQS(number_to_words(1000LL), "one thousand");
  EQS(ordinal_words(1000LL), "one thousandth");
  EQS(number_to_words(1001LL), "one thousand one");
  EQS(ordinal_words(1001LL), "one thousand first");
  EQS(number_to_words(1010LL), "one thousand ten");
  EQS(ordinal_words(1010LL), "one thousand tenth");
  EQS(number_to_words(12345LL), "twelve thousand three hundred forty-five");
  EQS(ordinal_words(12345LL), "twelve thousand three hundred forty-fifth");
  EQS(number_to_words(100000LL), "one hundred thousand");
  EQS(ordinal_words(100000LL), "one hundred thousandth");
  EQS(number_to_words(100001LL), "one hundred thousand one");
  EQS(ordinal_words(100001LL), "one hundred thousand first");
  EQS(number_to_words(1000000LL), "one million");
  EQS(ordinal_words(1000000LL), "one millionth");
  EQS(number_to_words(1000001LL), "one million one");
  EQS(ordinal_words(1000001LL), "one million first");
  EQS(number_to_words(123456789LL), "one hundred twenty-three million four hundred fifty-six thousand seven hundred eighty-nine");
  EQS(ordinal_words(123456789LL), "one hundred twenty-three million four hundred fifty-six thousand seven hundred eighty-ninth");
  EQS(number_to_words(1000000000LL), "one billion");
  EQS(ordinal_words(1000000000LL), "one billionth");
  EQS(number_to_words(2147483647LL), "two billion one hundred forty-seven million four hundred eighty-three thousand six hundred forty-seven");
  EQS(ordinal_words(2147483647LL), "two billion one hundred forty-seven million four hundred eighty-three thousand six hundred forty-seventh");
  EQS(number_to_words(-5LL), "minus five");
  EQS(ordinal_words(-5LL), "minus fifth");
  EQS(number_to_words(-1000LL), "minus one thousand");
  EQS(ordinal_words(-1000LL), "minus one thousandth");
  EQS(number_to_words(987654321012LL), "nine hundred eighty-seven billion six hundred fifty-four million three hundred twenty-one thousand twelve");
  EQS(ordinal_words(987654321012LL), "nine hundred eighty-seven billion six hundred fifty-four million three hundred twenty-one thousand twelfth");
  EQS(number_to_words(9223372036854775807LL), "nine quintillion two hundred twenty-three quadrillion three hundred seventy-two trillion thirty-six billion eight hundred fifty-four million seven hundred seventy-five thousand eight hundred seven");
  EQS(ordinal_words(9223372036854775807LL), "nine quintillion two hundred twenty-three quadrillion three hundred seventy-two trillion thirty-six billion eight hundred fifty-four million seven hundred seventy-five thousand eight hundred seventh");
  EQS(number_to_words(-9223372036854775807LL), "minus nine quintillion two hundred twenty-three quadrillion three hundred seventy-two trillion thirty-six billion eight hundred fifty-four million seven hundred seventy-five thousand eight hundred seven");
  EQS(ordinal_words(-9223372036854775807LL), "minus nine quintillion two hundred twenty-three quadrillion three hundred seventy-two trillion thirty-six billion eight hundred fifty-four million seven hundred seventy-five thousand eight hundred seventh");
  EQS(number_to_words(-9223372036854775807LL - 1), "minus nine quintillion two hundred twenty-three quadrillion three hundred seventy-two trillion thirty-six billion eight hundred fifty-four million seven hundred seventy-five thousand eight hundred eight");
  EQS(number_to_words(123), "one hundred twenty-three");
  EQS(number_to_words(1000000), "one million");
  CHECK_NEAR(words_to_number(number_to_words(0LL)), 0.0, 1e-15);
  CHECK_NEAR(words_to_number(number_to_words(5LL)), 5.0, 1e-15);
  CHECK_NEAR(words_to_number(number_to_words(21LL)), 21.0, 1e-15);
  CHECK_NEAR(words_to_number(number_to_words(100LL)), 100.0, 1e-15);
  CHECK_NEAR(words_to_number(number_to_words(105LL)), 105.0, 1e-15);
  CHECK_NEAR(words_to_number(number_to_words(1234LL)), 1234.0, 1e-15);
  CHECK_NEAR(words_to_number(number_to_words(2024LL)), 2024.0, 1e-15);
  CHECK_NEAR(words_to_number(number_to_words(-7LL)), -7.0, 1e-15);
  CHECK_NEAR(words_to_number(number_to_words(1000000LL)), 1000000.0, 1e-15);
  CHECK_NEAR(words_to_number(number_to_words(123456789LL)), 123456789.0, 1e-15);
  CHECK_NEAR(words_to_number(number_to_words(987654321012LL)), 987654321012.0, 1e-15);
  CHECK_NEAR(words_to_number(number_to_words(4503599627370496LL)), 4503599627370496.0, 1e-15);
  CHECK_NEAR(words_to_number("one hundred and five"), 105.0, 1e-15);
  CHECK_NEAR(words_to_number("Two Thousand, Twenty Four"), 2024.0, 1e-15);
  CHECK_NEAR(words_to_number("minus seven"), -7.0, 1e-15);
  CHECK_NAN(words_to_number(""));
  CHECK_NAN(words_to_number("banana"));
  CHECK_NAN(words_to_number("hundred"));
  CHECK_NEAR(words_to_number("twenty-one"), 21.0, 1e-15);
  CHECK_NEAR(words_to_number("one thousand two hundred thirty four"), 1234.0, 1e-15);
  CHECK_NEAR(words_to_number("negative three"), -3.0, 1e-15);
  CHECK_NAN(words_to_number("a million"));
  CHECK_NEAR(words_to_number("one and"), 1.0, 1e-15);
  CHECK_NEAR(words_to_number("zero"), 0.0, 1e-15);
  CHECK_NEAR(words_to_number("forty two"), 42.0, 1e-15);
  CHECK_NEAR(words_to_number("three hundred thousand"), 300000.0, 1e-15);
  CHECK_NEAR(words_to_number("one million two"), 1000002.0, 1e-15);
  CHECK_NEAR(words_to_number("seventy five thousand"), 75000.0, 1e-15);
  CHECK(true);
}
TEST(glob_and_like) {
  CHECK((glob_match("report_2024.csv", "report_*.csv")) == true);
  CHECK((glob_match("data.txt", "*.csv")) == false);
  CHECK((glob_match("abc", "a?c")) == true);
  CHECK((glob_match("abc", "a??c")) == false);
  CHECK((glob_match("a.b.c", "*.c")) == true);
  CHECK((glob_match("", "*")) == true);
  CHECK((glob_match("", "?")) == false);
  CHECK((glob_match("abc", "*")) == true);
  CHECK((glob_match("abc", "a*b*c")) == true);
  CHECK((glob_match("aXbYc", "a*b*c")) == true);
  CHECK((glob_match("file1", "file[0-9]")) == true);
  CHECK((glob_match("filea", "file[0-9]")) == false);
  CHECK((glob_match("filea", "file[!0-9]")) == true);
  CHECK((glob_match("é", "?")) == true);
  CHECK((glob_match("日本語", "日*")) == true);
  CHECK((glob_match("ab", "[ab][ab]")) == true);
  CHECK((glob_match("a]b", "a[]]b")) == true);
  CHECK((glob_match("a-b", "a[-]b")) == true);
  CHECK((glob_match("ABC", "abc")) == false);
  CHECK((glob_match("abcabc", "*abc")) == true);
  CHECK((glob_match("abcab", "*abc")) == false);
  CHECK((glob_match("mississippi", "m*iss*pi")) == true);
  CHECK((glob_match("mississippi", "m*iss*pp")) == false);
  CHECK((glob_match("x", "x*")) == true);
  CHECK((glob_match("xy", "x*y*")) == true);
  CHECK((glob_match("aaa", "a*a*a*a")) == false);
  CHECK((glob_match("a", "a*a")) == false);
  CHECK((glob_match("main.cpp", "*.[ch]pp")) == true);
  CHECK((glob_match("main.hpp", "*.[ch]pp")) == true);
  CHECK((glob_match("main.cpp", "*.[!c]pp")) == false);
  CHECK((glob_match("[x]", "[[]x[]]")) == true);
  CHECK((glob_match("a*b", "a[*]b")) == true);
  CHECK((glob_match("ñandú", "ñ*ú")) == true);
  CHECK((glob_match("tab\tname", "tab?name")) == true);
  CHECK((glob_match("ab", "ab*")) == true);
  CHECK((glob_match("ab", "*ab")) == true);
  CHECK((glob_match("ab", "*a*b*")) == true);
  CHECK((glob_match_ignore_case("README.MD", "*.md")) == true);
  CHECK((glob_match_ignore_case("Report.CSV", "report.*")) == true);
  CHECK((glob_match_ignore_case("É", "é")) == true);
  CHECK((glob_match_ignore_case("abc", "A?C")) == true);
  CHECK((glob_match_ignore_case("ABC", "[a-c][a-c][a-c]")) == true);
  CHECK((glob_match_ignore_case("xyz", "X*Z")) == true);
  CHECK((glob_match("abc", "a[b")) == false);
  CHECK((glob_match("a*c", "a\\*c")) == true);
  CHECK((glob_match("abc", "a\\*c")) == false);
  CHECK((matches_any_glob("notes.txt", (VS{"*.csv", "*.txt"}))) == true);
  CHECK((matches_any_glob("notes.md", (VS{"*.csv", "*.txt"}))) == false);
  CHECK((matches_any_glob("x", (VS{}))) == false);
  CHECK((sql_like("hello", "h%")) == true);
  CHECK((sql_like("hello", "%llo")) == true);
  CHECK((sql_like("hello", "h_llo")) == true);
  CHECK((sql_like("hello", "h_lo")) == false);
  CHECK((sql_like("hello", "%")) == true);
  CHECK((sql_like("", "%")) == true);
  CHECK((sql_like("", "_")) == false);
  CHECK((sql_like("Hello", "hello")) == true);
  CHECK((sql_like("a_b", "a_b")) == true);
  CHECK((sql_like("abc", "%b%")) == true);
  CHECK((sql_like("abc", "%d%")) == false);
  CHECK((sql_like("é", "_")) == true);
  CHECK((sql_like("100%", "100%")) == true);
  CHECK((sql_like("ab", "a%b%")) == true);
}
TEST(regex_engine) {
  struct Row { const char* pat; const char* text; bool full, search; const char* first; long idx; const char* all; long count; const char* groups; const char* g1; const char* sub; };
  static const Row rows[] = {
    {"abc", "", false, false, "", -1, "", 0, "", "", ""},
    {"abc", "abc", true, true, "abc", 0, "abc", 1, "", "", "<abc|>"},
    {"abc", "xxabcxx", false, true, "abc", 2, "abc", 1, "", "", "xx<abc|>xx"},
    {"abc", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"abc", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"abc", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"abc", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"abc", "ab ab abc", false, true, "abc", 6, "abc", 1, "", "", "ab ab <abc|>"},
    {"abc", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"abc", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"abc", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"abc", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"abc", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"abc", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"abc", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"abc", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"abc", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"abc", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"abc", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"abc", "abcd", false, true, "abc", 0, "abc", 1, "", "", "<abc|>d"},
    {"abc", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"abc", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"abc", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"abc", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"a.c", "", false, false, "", -1, "", 0, "", "", ""},
    {"a.c", "abc", true, true, "abc", 0, "abc", 1, "", "", "<abc|>"},
    {"a.c", "xxabcxx", false, true, "abc", 2, "abc", 1, "", "", "xx<abc|>xx"},
    {"a.c", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"a.c", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"a.c", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"a.c", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"a.c", "ab ab abc", false, true, "abc", 6, "abc", 1, "", "", "ab ab <abc|>"},
    {"a.c", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"a.c", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"a.c", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"a.c", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"a.c", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"a.c", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"a.c", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"a.c", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"a.c", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"a.c", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"a.c", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"a.c", "abcd", false, true, "abc", 0, "abc", 1, "", "", "<abc|>d"},
    {"a.c", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"a.c", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"a.c", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"a.c", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"a*", "", true, true, "", 0, "", 1, "", "", "<|>"},
    {"a*", "abc", false, true, "a", 0, "a\037\037\037", 4, "", "", "<a|><|>b<|>c<|>"},
    {"a*", "xxabcxx", false, true, "", 0, "\037\037a\037\037\037\037\037", 8, "", "", "<|>x<|>x<a|><|>b<|>c<|>x<|>x<|>"},
    {"a*", "aaa", true, true, "aaa", 0, "aaa\037", 2, "", "", "<aaa|><|>"},
    {"a*", "aab", false, true, "aa", 0, "aa\037\037", 3, "", "", "<aa|><|>b<|>"},
    {"a*", "ac", false, true, "a", 0, "a\037\037", 3, "", "", "<a|><|>c<|>"},
    {"a*", "color colour", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037", 13, "", "", "<|>c<|>o<|>l<|>o<|>r<|> <|>c<|>o<|>l<|>o<|>u<|>r<|>"},
    {"a*", "ab ab abc", false, true, "a", 0, "a\037\037\037a\037\037\037a\037\037\037", 10, "", "", "<a|><|>b<|> <a|><|>b<|> <a|><|>b<|>c<|>"},
    {"a*", "cat concat cat.", false, true, "", 0, "\037a\037\037\037\037\037\037\037a\037\037\037\037a\037\037\037", 16, "", "", "<|>c<a|><|>t<|> <|>c<|>o<|>n<|>c<a|><|>t<|> <|>c<a|><|>t<|>.<|>"},
    {"a*", "12-345 6-7", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037", 11, "", "", "<|>1<|>2<|>-<|>3<|>4<|>5<|> <|>6<|>-<|>7<|>"},
    {"a*", "Hello HELLO hello", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 18, "", "", "<|>H<|>e<|>l<|>l<|>o<|> <|>H<|>E<|>L<|>L<|>O<|> <|>h<|>e<|>l<|>l<|>o<|>"},
    {"a*", "a\nb", false, true, "a", 0, "a\037\037\037", 4, "", "", "<a|><|>\n<|>b<|>"},
    {"a*", "<a><b>", false, true, "", 0, "\037a\037\037\037\037\037", 7, "", "", "<|><<a|><|>><|><<|>b<|>><|>"},
    {"a*", "foo@bar.com, x@y.com", false, true, "", 0, "\037\037\037\037\037a\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 21, "", "", "<|>f<|>o<|>o<|>@<|>b<a|><|>r<|>.<|>c<|>o<|>m<|>,<|> <|>x<|>@<|>y<|>.<|>c<|>o<|>m<|>"},
    {"a*", "$12.50 and $3.99", false, true, "", 0, "\037\037\037\037\037\037\037a\037\037\037\037\037\037\037\037\037", 17, "", "", "<|>$<|>1<|>2<|>.<|>5<|>0<|> <a|><|>n<|>d<|> <|>$<|>3<|>.<|>9<|>9<|>"},
    {"a*", "A bC Dd", false, true, "", 0, "\037\037\037\037\037\037\037", 8, "", "", "<|>A<|> <|>b<|>C<|> <|>D<|>d<|>"},
    {"a*", "price [1] end]", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 15, "", "", "<|>p<|>r<|>i<|>c<|>e<|> <|>[<|>1<|>]<|> <|>e<|>n<|>d<|>]<|>"},
    {"a*", "a-z", false, true, "a", 0, "a\037\037\037", 4, "", "", "<a|><|>-<|>z<|>"},
    {"a*", "line1\nline2\nline3", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 18, "", "", "<|>l<|>i<|>n<|>e<|>1<|>\n<|>l<|>i<|>n<|>e<|>2<|>\n<|>l<|>i<|>n<|>e<|>3<|>"},
    {"a*", "abcd", false, true, "a", 0, "a\037\037\037\037", 5, "", "", "<a|><|>b<|>c<|>d<|>"},
    {"a*", "ééé ñé", false, true, "", 0, "\037\037\037\037\037\037", 7, "", "", "<|>é<|>é<|>é<|> <|>ñ<|>é<|>"},
    {"a*", "b", false, true, "", 0, "\037", 2, "", "", "<|>b<|>"},
    {"a*", "ca", false, true, "", 0, "\037a\037", 3, "", "", "<|>c<a|><|>"},
    {"a*", "x.y", false, true, "", 0, "\037\037\037", 4, "", "", "<|>x<|>.<|>y<|>"},
    {"a+b", "", false, false, "", -1, "", 0, "", "", ""},
    {"a+b", "abc", false, true, "ab", 0, "ab", 1, "", "", "<ab|>c"},
    {"a+b", "xxabcxx", false, true, "ab", 2, "ab", 1, "", "", "xx<ab|>cxx"},
    {"a+b", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"a+b", "aab", true, true, "aab", 0, "aab", 1, "", "", "<aab|>"},
    {"a+b", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"a+b", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"a+b", "ab ab abc", false, true, "ab", 0, "ab\037ab\037ab", 3, "", "", "<ab|> <ab|> <ab|>c"},
    {"a+b", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"a+b", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"a+b", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"a+b", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"a+b", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"a+b", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"a+b", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"a+b", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"a+b", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"a+b", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"a+b", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"a+b", "abcd", false, true, "ab", 0, "ab", 1, "", "", "<ab|>cd"},
    {"a+b", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"a+b", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"a+b", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"a+b", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"a?b", "", false, false, "", -1, "", 0, "", "", ""},
    {"a?b", "abc", false, true, "ab", 0, "ab", 1, "", "", "<ab|>c"},
    {"a?b", "xxabcxx", false, true, "ab", 2, "ab", 1, "", "", "xx<ab|>cxx"},
    {"a?b", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"a?b", "aab", false, true, "ab", 1, "ab", 1, "", "", "a<ab|>"},
    {"a?b", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"a?b", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"a?b", "ab ab abc", false, true, "ab", 0, "ab\037ab\037ab", 3, "", "", "<ab|> <ab|> <ab|>c"},
    {"a?b", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"a?b", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"a?b", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"a?b", "a\nb", false, true, "b", 2, "b", 1, "", "", "a\n<b|>"},
    {"a?b", "<a><b>", false, true, "b", 4, "b", 1, "", "", "<a><<b|>>"},
    {"a?b", "foo@bar.com, x@y.com", false, true, "b", 4, "b", 1, "", "", "foo@<b|>ar.com, x@y.com"},
    {"a?b", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"a?b", "A bC Dd", false, true, "b", 2, "b", 1, "", "", "A <b|>C Dd"},
    {"a?b", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"a?b", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"a?b", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"a?b", "abcd", false, true, "ab", 0, "ab", 1, "", "", "<ab|>cd"},
    {"a?b", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"a?b", "b", true, true, "b", 0, "b", 1, "", "", "<b|>"},
    {"a?b", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"a?b", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"colou?r", "", false, false, "", -1, "", 0, "", "", ""},
    {"colou?r", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"colou?r", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"colou?r", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"colou?r", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"colou?r", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"colou?r", "color colour", false, true, "color", 0, "color\037colour", 2, "", "", "<color|> <colour|>"},
    {"colou?r", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"colou?r", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"colou?r", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"colou?r", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"colou?r", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"colou?r", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"colou?r", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"colou?r", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"colou?r", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"colou?r", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"colou?r", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"colou?r", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"colou?r", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"colou?r", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"colou?r", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"colou?r", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"colou?r", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"^abc", "", false, false, "", -1, "", 0, "", "", ""},
    {"^abc", "abc", true, true, "abc", 0, "abc", 1, "", "", "<abc|>"},
    {"^abc", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"^abc", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"^abc", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"^abc", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"^abc", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"^abc", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"^abc", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"^abc", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"^abc", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"^abc", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"^abc", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"^abc", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"^abc", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"^abc", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"^abc", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"^abc", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"^abc", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"^abc", "abcd", false, true, "abc", 0, "abc", 1, "", "", "<abc|>d"},
    {"^abc", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"^abc", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"^abc", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"^abc", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"abc$", "", false, false, "", -1, "", 0, "", "", ""},
    {"abc$", "abc", true, true, "abc", 0, "abc", 1, "", "", "<abc|>"},
    {"abc$", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"abc$", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"abc$", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"abc$", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"abc$", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"abc$", "ab ab abc", false, true, "abc", 6, "abc", 1, "", "", "ab ab <abc|>"},
    {"abc$", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"abc$", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"abc$", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"abc$", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"abc$", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"abc$", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"abc$", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"abc$", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"abc$", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"abc$", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"abc$", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"abc$", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"abc$", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"abc$", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"abc$", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"abc$", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"^abc$", "", false, false, "", -1, "", 0, "", "", ""},
    {"^abc$", "abc", true, true, "abc", 0, "abc", 1, "", "", "<abc|>"},
    {"^abc$", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"^abc$", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"^abc$", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"^abc$", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"^abc$", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"^abc$", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"^abc$", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"^abc$", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"^abc$", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"^abc$", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"^abc$", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"^abc$", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"^abc$", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"^abc$", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"^abc$", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"^abc$", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"^abc$", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"^abc$", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"^abc$", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"^abc$", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"^abc$", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"^abc$", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"a|b|c", "", false, false, "", -1, "", 0, "", "", ""},
    {"a|b|c", "abc", false, true, "a", 0, "a\037b\037c", 3, "", "", "<a|><b|><c|>"},
    {"a|b|c", "xxabcxx", false, true, "a", 2, "a\037b\037c", 3, "", "", "xx<a|><b|><c|>xx"},
    {"a|b|c", "aaa", false, true, "a", 0, "a\037a\037a", 3, "", "", "<a|><a|><a|>"},
    {"a|b|c", "aab", false, true, "a", 0, "a\037a\037b", 3, "", "", "<a|><a|><b|>"},
    {"a|b|c", "ac", false, true, "a", 0, "a\037c", 2, "", "", "<a|><c|>"},
    {"a|b|c", "color colour", false, true, "c", 0, "c\037c", 2, "", "", "<c|>olor <c|>olour"},
    {"a|b|c", "ab ab abc", false, true, "a", 0, "a\037b\037a\037b\037a\037b\037c", 7, "", "", "<a|><b|> <a|><b|> <a|><b|><c|>"},
    {"a|b|c", "cat concat cat.", false, true, "c", 0, "c\037a\037c\037c\037a\037c\037a", 7, "", "", "<c|><a|>t <c|>on<c|><a|>t <c|><a|>t."},
    {"a|b|c", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"a|b|c", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"a|b|c", "a\nb", false, true, "a", 0, "a\037b", 2, "", "", "<a|>\n<b|>"},
    {"a|b|c", "<a><b>", false, true, "a", 1, "a\037b", 2, "", "", "<<a|>><<b|>>"},
    {"a|b|c", "foo@bar.com, x@y.com", false, true, "b", 4, "b\037a\037c\037c", 4, "", "", "foo@<b|><a|>r.<c|>om, x@y.<c|>om"},
    {"a|b|c", "$12.50 and $3.99", false, true, "a", 7, "a", 1, "", "", "$12.50 <a|>nd $3.99"},
    {"a|b|c", "A bC Dd", false, true, "b", 2, "b", 1, "", "", "A <b|>C Dd"},
    {"a|b|c", "price [1] end]", false, true, "c", 3, "c", 1, "", "", "pri<c|>e [1] end]"},
    {"a|b|c", "a-z", false, true, "a", 0, "a", 1, "", "", "<a|>-z"},
    {"a|b|c", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"a|b|c", "abcd", false, true, "a", 0, "a\037b\037c", 3, "", "", "<a|><b|><c|>d"},
    {"a|b|c", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"a|b|c", "b", true, true, "b", 0, "b", 1, "", "", "<b|>"},
    {"a|b|c", "ca", false, true, "c", 0, "c\037a", 2, "", "", "<c|><a|>"},
    {"a|b|c", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"(ab)+", "", false, false, "", -1, "", 0, "", "", ""},
    {"(ab)+", "abc", false, true, "ab", 0, "ab", 1, "ab", "ab", "<ab|ab>c"},
    {"(ab)+", "xxabcxx", false, true, "ab", 2, "ab", 1, "ab", "ab", "xx<ab|ab>cxx"},
    {"(ab)+", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"(ab)+", "aab", false, true, "ab", 1, "ab", 1, "ab", "ab", "a<ab|ab>"},
    {"(ab)+", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"(ab)+", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"(ab)+", "ab ab abc", false, true, "ab", 0, "ab\037ab\037ab", 3, "ab", "ab", "<ab|ab> <ab|ab> <ab|ab>c"},
    {"(ab)+", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"(ab)+", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"(ab)+", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"(ab)+", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"(ab)+", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"(ab)+", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"(ab)+", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"(ab)+", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"(ab)+", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"(ab)+", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"(ab)+", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"(ab)+", "abcd", false, true, "ab", 0, "ab", 1, "ab", "ab", "<ab|ab>cd"},
    {"(ab)+", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"(ab)+", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"(ab)+", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"(ab)+", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"(?:ab)+c", "", false, false, "", -1, "", 0, "", "", ""},
    {"(?:ab)+c", "abc", true, true, "abc", 0, "abc", 1, "", "", "<abc|>"},
    {"(?:ab)+c", "xxabcxx", false, true, "abc", 2, "abc", 1, "", "", "xx<abc|>xx"},
    {"(?:ab)+c", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"(?:ab)+c", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"(?:ab)+c", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"(?:ab)+c", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"(?:ab)+c", "ab ab abc", false, true, "abc", 6, "abc", 1, "", "", "ab ab <abc|>"},
    {"(?:ab)+c", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"(?:ab)+c", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"(?:ab)+c", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"(?:ab)+c", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"(?:ab)+c", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"(?:ab)+c", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"(?:ab)+c", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"(?:ab)+c", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"(?:ab)+c", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"(?:ab)+c", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"(?:ab)+c", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"(?:ab)+c", "abcd", false, true, "abc", 0, "abc", 1, "", "", "<abc|>d"},
    {"(?:ab)+c", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"(?:ab)+c", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"(?:ab)+c", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"(?:ab)+c", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"[a-c]+", "", false, false, "", -1, "", 0, "", "", ""},
    {"[a-c]+", "abc", true, true, "abc", 0, "abc", 1, "", "", "<abc|>"},
    {"[a-c]+", "xxabcxx", false, true, "abc", 2, "abc", 1, "", "", "xx<abc|>xx"},
    {"[a-c]+", "aaa", true, true, "aaa", 0, "aaa", 1, "", "", "<aaa|>"},
    {"[a-c]+", "aab", true, true, "aab", 0, "aab", 1, "", "", "<aab|>"},
    {"[a-c]+", "ac", true, true, "ac", 0, "ac", 1, "", "", "<ac|>"},
    {"[a-c]+", "color colour", false, true, "c", 0, "c\037c", 2, "", "", "<c|>olor <c|>olour"},
    {"[a-c]+", "ab ab abc", false, true, "ab", 0, "ab\037ab\037abc", 3, "", "", "<ab|> <ab|> <abc|>"},
    {"[a-c]+", "cat concat cat.", false, true, "ca", 0, "ca\037c\037ca\037ca", 4, "", "", "<ca|>t <c|>on<ca|>t <ca|>t."},
    {"[a-c]+", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"[a-c]+", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"[a-c]+", "a\nb", false, true, "a", 0, "a\037b", 2, "", "", "<a|>\n<b|>"},
    {"[a-c]+", "<a><b>", false, true, "a", 1, "a\037b", 2, "", "", "<<a|>><<b|>>"},
    {"[a-c]+", "foo@bar.com, x@y.com", false, true, "ba", 4, "ba\037c\037c", 3, "", "", "foo@<ba|>r.<c|>om, x@y.<c|>om"},
    {"[a-c]+", "$12.50 and $3.99", false, true, "a", 7, "a", 1, "", "", "$12.50 <a|>nd $3.99"},
    {"[a-c]+", "A bC Dd", false, true, "b", 2, "b", 1, "", "", "A <b|>C Dd"},
    {"[a-c]+", "price [1] end]", false, true, "c", 3, "c", 1, "", "", "pri<c|>e [1] end]"},
    {"[a-c]+", "a-z", false, true, "a", 0, "a", 1, "", "", "<a|>-z"},
    {"[a-c]+", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"[a-c]+", "abcd", false, true, "abc", 0, "abc", 1, "", "", "<abc|>d"},
    {"[a-c]+", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"[a-c]+", "b", true, true, "b", 0, "b", 1, "", "", "<b|>"},
    {"[a-c]+", "ca", true, true, "ca", 0, "ca", 1, "", "", "<ca|>"},
    {"[a-c]+", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"[^a-c]+", "", false, false, "", -1, "", 0, "", "", ""},
    {"[^a-c]+", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"[^a-c]+", "xxabcxx", false, true, "xx", 0, "xx\037xx", 2, "", "", "<xx|>abc<xx|>"},
    {"[^a-c]+", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"[^a-c]+", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"[^a-c]+", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"[^a-c]+", "color colour", false, true, "olor ", 1, "olor \037olour", 2, "", "", "c<olor |>c<olour|>"},
    {"[^a-c]+", "ab ab abc", false, true, " ", 2, " \037 ", 2, "", "", "ab< |>ab< |>abc"},
    {"[^a-c]+", "cat concat cat.", false, true, "t ", 2, "t \037on\037t \037t.", 4, "", "", "ca<t |>c<on|>ca<t |>ca<t.|>"},
    {"[^a-c]+", "12-345 6-7", true, true, "12-345 6-7", 0, "12-345 6-7", 1, "", "", "<12-345 6-7|>"},
    {"[^a-c]+", "Hello HELLO hello", true, true, "Hello HELLO hello", 0, "Hello HELLO hello", 1, "", "", "<Hello HELLO hello|>"},
    {"[^a-c]+", "a\nb", false, true, "\n", 1, "\n", 1, "", "", "a<\n|>b"},
    {"[^a-c]+", "<a><b>", false, true, "<", 0, "<\037><\037>", 3, "", "", "<<|>a<><|>b<>|>"},
    {"[^a-c]+", "foo@bar.com, x@y.com", false, true, "foo@", 0, "foo@\037r.\037om, x@y.\037om", 4, "", "", "<foo@|>ba<r.|>c<om, x@y.|>c<om|>"},
    {"[^a-c]+", "$12.50 and $3.99", false, true, "$12.50 ", 0, "$12.50 \037nd $3.99", 2, "", "", "<$12.50 |>a<nd $3.99|>"},
    {"[^a-c]+", "A bC Dd", false, true, "A ", 0, "A \037C Dd", 2, "", "", "<A |>b<C Dd|>"},
    {"[^a-c]+", "price [1] end]", false, true, "pri", 0, "pri\037e [1] end]", 2, "", "", "<pri|>c<e [1] end]|>"},
    {"[^a-c]+", "a-z", false, true, "-z", 1, "-z", 1, "", "", "a<-z|>"},
    {"[^a-c]+", "line1\nline2\nline3", true, true, "line1\nline2\nline3", 0, "line1\nline2\nline3", 1, "", "", "<line1\nline2\nline3|>"},
    {"[^a-c]+", "abcd", false, true, "d", 3, "d", 1, "", "", "abc<d|>"},
    {"[^a-c]+", "ééé ñé", true, true, "ééé ñé", 0, "ééé ñé", 1, "", "", "<ééé ñé|>"},
    {"[^a-c]+", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"[^a-c]+", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"[^a-c]+", "x.y", true, true, "x.y", 0, "x.y", 1, "", "", "<x.y|>"},
    {"\\d+", "", false, false, "", -1, "", 0, "", "", ""},
    {"\\d+", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"\\d+", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"\\d+", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"\\d+", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"\\d+", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"\\d+", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"\\d+", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"\\d+", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"\\d+", "12-345 6-7", false, true, "12", 0, "12\037345\0376\0377", 4, "", "", "<12|>-<345|> <6|>-<7|>"},
    {"\\d+", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"\\d+", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"\\d+", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"\\d+", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"\\d+", "$12.50 and $3.99", false, true, "12", 1, "12\03750\0373\03799", 4, "", "", "$<12|>.<50|> and $<3|>.<99|>"},
    {"\\d+", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"\\d+", "price [1] end]", false, true, "1", 7, "1", 1, "", "", "price [<1|>] end]"},
    {"\\d+", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"\\d+", "line1\nline2\nline3", false, true, "1", 4, "1\0372\0373", 3, "", "", "line<1|>\nline<2|>\nline<3|>"},
    {"\\d+", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"\\d+", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"\\d+", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"\\d+", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"\\d+", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"\\D+", "", false, false, "", -1, "", 0, "", "", ""},
    {"\\D+", "abc", true, true, "abc", 0, "abc", 1, "", "", "<abc|>"},
    {"\\D+", "xxabcxx", true, true, "xxabcxx", 0, "xxabcxx", 1, "", "", "<xxabcxx|>"},
    {"\\D+", "aaa", true, true, "aaa", 0, "aaa", 1, "", "", "<aaa|>"},
    {"\\D+", "aab", true, true, "aab", 0, "aab", 1, "", "", "<aab|>"},
    {"\\D+", "ac", true, true, "ac", 0, "ac", 1, "", "", "<ac|>"},
    {"\\D+", "color colour", true, true, "color colour", 0, "color colour", 1, "", "", "<color colour|>"},
    {"\\D+", "ab ab abc", true, true, "ab ab abc", 0, "ab ab abc", 1, "", "", "<ab ab abc|>"},
    {"\\D+", "cat concat cat.", true, true, "cat concat cat.", 0, "cat concat cat.", 1, "", "", "<cat concat cat.|>"},
    {"\\D+", "12-345 6-7", false, true, "-", 2, "-\037 \037-", 3, "", "", "12<-|>345< |>6<-|>7"},
    {"\\D+", "Hello HELLO hello", true, true, "Hello HELLO hello", 0, "Hello HELLO hello", 1, "", "", "<Hello HELLO hello|>"},
    {"\\D+", "a\nb", true, true, "a\nb", 0, "a\nb", 1, "", "", "<a\nb|>"},
    {"\\D+", "<a><b>", true, true, "<a><b>", 0, "<a><b>", 1, "", "", "<<a><b>|>"},
    {"\\D+", "foo@bar.com, x@y.com", true, true, "foo@bar.com, x@y.com", 0, "foo@bar.com, x@y.com", 1, "", "", "<foo@bar.com, x@y.com|>"},
    {"\\D+", "$12.50 and $3.99", false, true, "$", 0, "$\037.\037 and $\037.", 4, "", "", "<$|>12<.|>50< and $|>3<.|>99"},
    {"\\D+", "A bC Dd", true, true, "A bC Dd", 0, "A bC Dd", 1, "", "", "<A bC Dd|>"},
    {"\\D+", "price [1] end]", false, true, "price [", 0, "price [\037] end]", 2, "", "", "<price [|>1<] end]|>"},
    {"\\D+", "a-z", true, true, "a-z", 0, "a-z", 1, "", "", "<a-z|>"},
    {"\\D+", "line1\nline2\nline3", false, true, "line", 0, "line\037\nline\037\nline", 3, "", "", "<line|>1<\nline|>2<\nline|>3"},
    {"\\D+", "abcd", true, true, "abcd", 0, "abcd", 1, "", "", "<abcd|>"},
    {"\\D+", "ééé ñé", true, true, "ééé ñé", 0, "ééé ñé", 1, "", "", "<ééé ñé|>"},
    {"\\D+", "b", true, true, "b", 0, "b", 1, "", "", "<b|>"},
    {"\\D+", "ca", true, true, "ca", 0, "ca", 1, "", "", "<ca|>"},
    {"\\D+", "x.y", true, true, "x.y", 0, "x.y", 1, "", "", "<x.y|>"},
    {"\\w+", "", false, false, "", -1, "", 0, "", "", ""},
    {"\\w+", "abc", true, true, "abc", 0, "abc", 1, "", "", "<abc|>"},
    {"\\w+", "xxabcxx", true, true, "xxabcxx", 0, "xxabcxx", 1, "", "", "<xxabcxx|>"},
    {"\\w+", "aaa", true, true, "aaa", 0, "aaa", 1, "", "", "<aaa|>"},
    {"\\w+", "aab", true, true, "aab", 0, "aab", 1, "", "", "<aab|>"},
    {"\\w+", "ac", true, true, "ac", 0, "ac", 1, "", "", "<ac|>"},
    {"\\w+", "color colour", false, true, "color", 0, "color\037colour", 2, "", "", "<color|> <colour|>"},
    {"\\w+", "ab ab abc", false, true, "ab", 0, "ab\037ab\037abc", 3, "", "", "<ab|> <ab|> <abc|>"},
    {"\\w+", "cat concat cat.", false, true, "cat", 0, "cat\037concat\037cat", 3, "", "", "<cat|> <concat|> <cat|>."},
    {"\\w+", "12-345 6-7", false, true, "12", 0, "12\037345\0376\0377", 4, "", "", "<12|>-<345|> <6|>-<7|>"},
    {"\\w+", "Hello HELLO hello", false, true, "Hello", 0, "Hello\037HELLO\037hello", 3, "", "", "<Hello|> <HELLO|> <hello|>"},
    {"\\w+", "a\nb", false, true, "a", 0, "a\037b", 2, "", "", "<a|>\n<b|>"},
    {"\\w+", "<a><b>", false, true, "a", 1, "a\037b", 2, "", "", "<<a|>><<b|>>"},
    {"\\w+", "foo@bar.com, x@y.com", false, true, "foo", 0, "foo\037bar\037com\037x\037y\037com", 6, "", "", "<foo|>@<bar|>.<com|>, <x|>@<y|>.<com|>"},
    {"\\w+", "$12.50 and $3.99", false, true, "12", 1, "12\03750\037and\0373\03799", 5, "", "", "$<12|>.<50|> <and|> $<3|>.<99|>"},
    {"\\w+", "A bC Dd", false, true, "A", 0, "A\037bC\037Dd", 3, "", "", "<A|> <bC|> <Dd|>"},
    {"\\w+", "price [1] end]", false, true, "price", 0, "price\0371\037end", 3, "", "", "<price|> [<1|>] <end|>]"},
    {"\\w+", "a-z", false, true, "a", 0, "a\037z", 2, "", "", "<a|>-<z|>"},
    {"\\w+", "line1\nline2\nline3", false, true, "line1", 0, "line1\037line2\037line3", 3, "", "", "<line1|>\n<line2|>\n<line3|>"},
    {"\\w+", "abcd", true, true, "abcd", 0, "abcd", 1, "", "", "<abcd|>"},
    {"\\w+", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"\\w+", "b", true, true, "b", 0, "b", 1, "", "", "<b|>"},
    {"\\w+", "ca", true, true, "ca", 0, "ca", 1, "", "", "<ca|>"},
    {"\\w+", "x.y", false, true, "x", 0, "x\037y", 2, "", "", "<x|>.<y|>"},
    {"\\W+", "", false, false, "", -1, "", 0, "", "", ""},
    {"\\W+", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"\\W+", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"\\W+", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"\\W+", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"\\W+", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"\\W+", "color colour", false, true, " ", 5, " ", 1, "", "", "color< |>colour"},
    {"\\W+", "ab ab abc", false, true, " ", 2, " \037 ", 2, "", "", "ab< |>ab< |>abc"},
    {"\\W+", "cat concat cat.", false, true, " ", 3, " \037 \037.", 3, "", "", "cat< |>concat< |>cat<.|>"},
    {"\\W+", "12-345 6-7", false, true, "-", 2, "-\037 \037-", 3, "", "", "12<-|>345< |>6<-|>7"},
    {"\\W+", "Hello HELLO hello", false, true, " ", 5, " \037 ", 2, "", "", "Hello< |>HELLO< |>hello"},
    {"\\W+", "a\nb", false, true, "\n", 1, "\n", 1, "", "", "a<\n|>b"},
    {"\\W+", "<a><b>", false, true, "<", 0, "<\037><\037>", 3, "", "", "<<|>a<><|>b<>|>"},
    {"\\W+", "foo@bar.com, x@y.com", false, true, "@", 3, "@\037.\037, \037@\037.", 5, "", "", "foo<@|>bar<.|>com<, |>x<@|>y<.|>com"},
    {"\\W+", "$12.50 and $3.99", false, true, "$", 0, "$\037.\037 \037 $\037.", 5, "", "", "<$|>12<.|>50< |>and< $|>3<.|>99"},
    {"\\W+", "A bC Dd", false, true, " ", 1, " \037 ", 2, "", "", "A< |>bC< |>Dd"},
    {"\\W+", "price [1] end]", false, true, " [", 5, " [\037] \037]", 3, "", "", "price< [|>1<] |>end<]|>"},
    {"\\W+", "a-z", false, true, "-", 1, "-", 1, "", "", "a<-|>z"},
    {"\\W+", "line1\nline2\nline3", false, true, "\n", 5, "\n\037\n", 2, "", "", "line1<\n|>line2<\n|>line3"},
    {"\\W+", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"\\W+", "ééé ñé", true, true, "ééé ñé", 0, "ééé ñé", 1, "", "", "<ééé ñé|>"},
    {"\\W+", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"\\W+", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"\\W+", "x.y", false, true, ".", 1, ".", 1, "", "", "x<.|>y"},
    {"\\s+", "", false, false, "", -1, "", 0, "", "", ""},
    {"\\s+", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"\\s+", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"\\s+", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"\\s+", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"\\s+", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"\\s+", "color colour", false, true, " ", 5, " ", 1, "", "", "color< |>colour"},
    {"\\s+", "ab ab abc", false, true, " ", 2, " \037 ", 2, "", "", "ab< |>ab< |>abc"},
    {"\\s+", "cat concat cat.", false, true, " ", 3, " \037 ", 2, "", "", "cat< |>concat< |>cat."},
    {"\\s+", "12-345 6-7", false, true, " ", 6, " ", 1, "", "", "12-345< |>6-7"},
    {"\\s+", "Hello HELLO hello", false, true, " ", 5, " \037 ", 2, "", "", "Hello< |>HELLO< |>hello"},
    {"\\s+", "a\nb", false, true, "\n", 1, "\n", 1, "", "", "a<\n|>b"},
    {"\\s+", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"\\s+", "foo@bar.com, x@y.com", false, true, " ", 12, " ", 1, "", "", "foo@bar.com,< |>x@y.com"},
    {"\\s+", "$12.50 and $3.99", false, true, " ", 6, " \037 ", 2, "", "", "$12.50< |>and< |>$3.99"},
    {"\\s+", "A bC Dd", false, true, " ", 1, " \037 ", 2, "", "", "A< |>bC< |>Dd"},
    {"\\s+", "price [1] end]", false, true, " ", 5, " \037 ", 2, "", "", "price< |>[1]< |>end]"},
    {"\\s+", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"\\s+", "line1\nline2\nline3", false, true, "\n", 5, "\n\037\n", 2, "", "", "line1<\n|>line2<\n|>line3"},
    {"\\s+", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"\\s+", "ééé ñé", false, true, " ", 3, " ", 1, "", "", "ééé< |>ñé"},
    {"\\s+", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"\\s+", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"\\s+", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"\\bcat\\b", "", false, false, "", -1, "", 0, "", "", ""},
    {"\\bcat\\b", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"\\bcat\\b", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"\\bcat\\b", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"\\bcat\\b", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"\\bcat\\b", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"\\bcat\\b", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"\\bcat\\b", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"\\bcat\\b", "cat concat cat.", false, true, "cat", 0, "cat\037cat", 2, "", "", "<cat|> concat <cat|>."},
    {"\\bcat\\b", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"\\bcat\\b", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"\\bcat\\b", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"\\bcat\\b", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"\\bcat\\b", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"\\bcat\\b", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"\\bcat\\b", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"\\bcat\\b", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"\\bcat\\b", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"\\bcat\\b", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"\\bcat\\b", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"\\bcat\\b", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"\\bcat\\b", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"\\bcat\\b", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"\\bcat\\b", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"\\Bcat", "", false, false, "", -1, "", 0, "", "", ""},
    {"\\Bcat", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"\\Bcat", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"\\Bcat", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"\\Bcat", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"\\Bcat", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"\\Bcat", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"\\Bcat", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"\\Bcat", "cat concat cat.", false, true, "cat", 7, "cat", 1, "", "", "cat con<cat|> cat."},
    {"\\Bcat", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"\\Bcat", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"\\Bcat", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"\\Bcat", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"\\Bcat", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"\\Bcat", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"\\Bcat", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"\\Bcat", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"\\Bcat", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"\\Bcat", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"\\Bcat", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"\\Bcat", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"\\Bcat", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"\\Bcat", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"\\Bcat", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"a{2}", "", false, false, "", -1, "", 0, "", "", ""},
    {"a{2}", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"a{2}", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"a{2}", "aaa", false, true, "aa", 0, "aa", 1, "", "", "<aa|>a"},
    {"a{2}", "aab", false, true, "aa", 0, "aa", 1, "", "", "<aa|>b"},
    {"a{2}", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"a{2}", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"a{2}", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"a{2}", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"a{2}", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"a{2}", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"a{2}", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"a{2}", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"a{2}", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"a{2}", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"a{2}", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"a{2}", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"a{2}", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"a{2}", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"a{2}", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"a{2}", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"a{2}", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"a{2}", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"a{2}", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"a{2,}", "", false, false, "", -1, "", 0, "", "", ""},
    {"a{2,}", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"a{2,}", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"a{2,}", "aaa", true, true, "aaa", 0, "aaa", 1, "", "", "<aaa|>"},
    {"a{2,}", "aab", false, true, "aa", 0, "aa", 1, "", "", "<aa|>b"},
    {"a{2,}", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"a{2,}", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"a{2,}", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"a{2,}", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"a{2,}", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"a{2,}", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"a{2,}", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"a{2,}", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"a{2,}", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"a{2,}", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"a{2,}", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"a{2,}", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"a{2,}", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"a{2,}", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"a{2,}", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"a{2,}", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"a{2,}", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"a{2,}", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"a{2,}", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"a{2,3}", "", false, false, "", -1, "", 0, "", "", ""},
    {"a{2,3}", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"a{2,3}", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"a{2,3}", "aaa", true, true, "aaa", 0, "aaa", 1, "", "", "<aaa|>"},
    {"a{2,3}", "aab", false, true, "aa", 0, "aa", 1, "", "", "<aa|>b"},
    {"a{2,3}", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"a{2,3}", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"a{2,3}", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"a{2,3}", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"a{2,3}", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"a{2,3}", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"a{2,3}", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"a{2,3}", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"a{2,3}", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"a{2,3}", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"a{2,3}", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"a{2,3}", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"a{2,3}", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"a{2,3}", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"a{2,3}", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"a{2,3}", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"a{2,3}", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"a{2,3}", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"a{2,3}", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"a{,2}", "", true, true, "", 0, "", 1, "", "", "<|>"},
    {"a{,2}", "abc", false, true, "a", 0, "a\037\037\037", 4, "", "", "<a|><|>b<|>c<|>"},
    {"a{,2}", "xxabcxx", false, true, "", 0, "\037\037a\037\037\037\037\037", 8, "", "", "<|>x<|>x<a|><|>b<|>c<|>x<|>x<|>"},
    {"a{,2}", "aaa", false, true, "aa", 0, "aa\037a\037", 3, "", "", "<aa|><a|><|>"},
    {"a{,2}", "aab", false, true, "aa", 0, "aa\037\037", 3, "", "", "<aa|><|>b<|>"},
    {"a{,2}", "ac", false, true, "a", 0, "a\037\037", 3, "", "", "<a|><|>c<|>"},
    {"a{,2}", "color colour", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037", 13, "", "", "<|>c<|>o<|>l<|>o<|>r<|> <|>c<|>o<|>l<|>o<|>u<|>r<|>"},
    {"a{,2}", "ab ab abc", false, true, "a", 0, "a\037\037\037a\037\037\037a\037\037\037", 10, "", "", "<a|><|>b<|> <a|><|>b<|> <a|><|>b<|>c<|>"},
    {"a{,2}", "cat concat cat.", false, true, "", 0, "\037a\037\037\037\037\037\037\037a\037\037\037\037a\037\037\037", 16, "", "", "<|>c<a|><|>t<|> <|>c<|>o<|>n<|>c<a|><|>t<|> <|>c<a|><|>t<|>.<|>"},
    {"a{,2}", "12-345 6-7", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037", 11, "", "", "<|>1<|>2<|>-<|>3<|>4<|>5<|> <|>6<|>-<|>7<|>"},
    {"a{,2}", "Hello HELLO hello", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 18, "", "", "<|>H<|>e<|>l<|>l<|>o<|> <|>H<|>E<|>L<|>L<|>O<|> <|>h<|>e<|>l<|>l<|>o<|>"},
    {"a{,2}", "a\nb", false, true, "a", 0, "a\037\037\037", 4, "", "", "<a|><|>\n<|>b<|>"},
    {"a{,2}", "<a><b>", false, true, "", 0, "\037a\037\037\037\037\037", 7, "", "", "<|><<a|><|>><|><<|>b<|>><|>"},
    {"a{,2}", "foo@bar.com, x@y.com", false, true, "", 0, "\037\037\037\037\037a\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 21, "", "", "<|>f<|>o<|>o<|>@<|>b<a|><|>r<|>.<|>c<|>o<|>m<|>,<|> <|>x<|>@<|>y<|>.<|>c<|>o<|>m<|>"},
    {"a{,2}", "$12.50 and $3.99", false, true, "", 0, "\037\037\037\037\037\037\037a\037\037\037\037\037\037\037\037\037", 17, "", "", "<|>$<|>1<|>2<|>.<|>5<|>0<|> <a|><|>n<|>d<|> <|>$<|>3<|>.<|>9<|>9<|>"},
    {"a{,2}", "A bC Dd", false, true, "", 0, "\037\037\037\037\037\037\037", 8, "", "", "<|>A<|> <|>b<|>C<|> <|>D<|>d<|>"},
    {"a{,2}", "price [1] end]", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 15, "", "", "<|>p<|>r<|>i<|>c<|>e<|> <|>[<|>1<|>]<|> <|>e<|>n<|>d<|>]<|>"},
    {"a{,2}", "a-z", false, true, "a", 0, "a\037\037\037", 4, "", "", "<a|><|>-<|>z<|>"},
    {"a{,2}", "line1\nline2\nline3", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 18, "", "", "<|>l<|>i<|>n<|>e<|>1<|>\n<|>l<|>i<|>n<|>e<|>2<|>\n<|>l<|>i<|>n<|>e<|>3<|>"},
    {"a{,2}", "abcd", false, true, "a", 0, "a\037\037\037\037", 5, "", "", "<a|><|>b<|>c<|>d<|>"},
    {"a{,2}", "ééé ñé", false, true, "", 0, "\037\037\037\037\037\037", 7, "", "", "<|>é<|>é<|>é<|> <|>ñ<|>é<|>"},
    {"a{,2}", "b", false, true, "", 0, "\037", 2, "", "", "<|>b<|>"},
    {"a{,2}", "ca", false, true, "", 0, "\037a\037", 3, "", "", "<|>c<a|><|>"},
    {"a{,2}", "x.y", false, true, "", 0, "\037\037\037", 4, "", "", "<|>x<|>.<|>y<|>"},
    {"x*?y", "", false, false, "", -1, "", 0, "", "", ""},
    {"x*?y", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"x*?y", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"x*?y", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"x*?y", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"x*?y", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"x*?y", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"x*?y", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"x*?y", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"x*?y", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"x*?y", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"x*?y", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"x*?y", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"x*?y", "foo@bar.com, x@y.com", false, true, "y", 15, "y", 1, "", "", "foo@bar.com, x@<y|>.com"},
    {"x*?y", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"x*?y", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"x*?y", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"x*?y", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"x*?y", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"x*?y", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"x*?y", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"x*?y", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"x*?y", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"x*?y", "x.y", false, true, "y", 2, "y", 1, "", "", "x.<y|>"},
    {"a+?", "", false, false, "", -1, "", 0, "", "", ""},
    {"a+?", "abc", false, true, "a", 0, "a", 1, "", "", "<a|>bc"},
    {"a+?", "xxabcxx", false, true, "a", 2, "a", 1, "", "", "xx<a|>bcxx"},
    {"a+?", "aaa", true, true, "a", 0, "a\037a\037a", 3, "", "", "<a|><a|><a|>"},
    {"a+?", "aab", false, true, "a", 0, "a\037a", 2, "", "", "<a|><a|>b"},
    {"a+?", "ac", false, true, "a", 0, "a", 1, "", "", "<a|>c"},
    {"a+?", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"a+?", "ab ab abc", false, true, "a", 0, "a\037a\037a", 3, "", "", "<a|>b <a|>b <a|>bc"},
    {"a+?", "cat concat cat.", false, true, "a", 1, "a\037a\037a", 3, "", "", "c<a|>t conc<a|>t c<a|>t."},
    {"a+?", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"a+?", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"a+?", "a\nb", false, true, "a", 0, "a", 1, "", "", "<a|>\nb"},
    {"a+?", "<a><b>", false, true, "a", 1, "a", 1, "", "", "<<a|>><b>"},
    {"a+?", "foo@bar.com, x@y.com", false, true, "a", 5, "a", 1, "", "", "foo@b<a|>r.com, x@y.com"},
    {"a+?", "$12.50 and $3.99", false, true, "a", 7, "a", 1, "", "", "$12.50 <a|>nd $3.99"},
    {"a+?", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"a+?", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"a+?", "a-z", false, true, "a", 0, "a", 1, "", "", "<a|>-z"},
    {"a+?", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"a+?", "abcd", false, true, "a", 0, "a", 1, "", "", "<a|>bcd"},
    {"a+?", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"a+?", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"a+?", "ca", false, true, "a", 1, "a", 1, "", "", "c<a|>"},
    {"a+?", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"<.*>", "", false, false, "", -1, "", 0, "", "", ""},
    {"<.*>", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"<.*>", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"<.*>", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"<.*>", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"<.*>", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"<.*>", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"<.*>", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"<.*>", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"<.*>", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"<.*>", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"<.*>", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"<.*>", "<a><b>", true, true, "<a><b>", 0, "<a><b>", 1, "", "", "<<a><b>|>"},
    {"<.*>", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"<.*>", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"<.*>", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"<.*>", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"<.*>", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"<.*>", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"<.*>", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"<.*>", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"<.*>", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"<.*>", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"<.*>", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"<.*?>", "", false, false, "", -1, "", 0, "", "", ""},
    {"<.*?>", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"<.*?>", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"<.*?>", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"<.*?>", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"<.*?>", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"<.*?>", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"<.*?>", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"<.*?>", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"<.*?>", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"<.*?>", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"<.*?>", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"<.*?>", "<a><b>", true, true, "<a>", 0, "<a>\037<b>", 2, "", "", "<<a>|><<b>|>"},
    {"<.*?>", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"<.*?>", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"<.*?>", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"<.*?>", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"<.*?>", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"<.*?>", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"<.*?>", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"<.*?>", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"<.*?>", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"<.*?>", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"<.*?>", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"(\\d+)-(\\d+)", "", false, false, "", -1, "", 0, "", "", ""},
    {"(\\d+)-(\\d+)", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"(\\d+)-(\\d+)", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"(\\d+)-(\\d+)", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"(\\d+)-(\\d+)", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"(\\d+)-(\\d+)", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"(\\d+)-(\\d+)", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"(\\d+)-(\\d+)", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"(\\d+)-(\\d+)", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"(\\d+)-(\\d+)", "12-345 6-7", false, true, "12-345", 0, "12-345\0376-7", 2, "12\037345", "12", "<12-345|12> <6-7|6>"},
    {"(\\d+)-(\\d+)", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"(\\d+)-(\\d+)", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"(\\d+)-(\\d+)", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"(\\d+)-(\\d+)", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"(\\d+)-(\\d+)", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"(\\d+)-(\\d+)", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"(\\d+)-(\\d+)", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"(\\d+)-(\\d+)", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"(\\d+)-(\\d+)", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"(\\d+)-(\\d+)", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"(\\d+)-(\\d+)", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"(\\d+)-(\\d+)", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"(\\d+)-(\\d+)", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"(\\d+)-(\\d+)", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"(a|ab)(c|bcd)(d*)", "", false, false, "", -1, "", 0, "", "", ""},
    {"(a|ab)(c|bcd)(d*)", "abc", true, true, "abc", 0, "abc", 1, "ab\037c\037", "ab", "<abc|ab>"},
    {"(a|ab)(c|bcd)(d*)", "xxabcxx", false, true, "abc", 2, "abc", 1, "ab\037c\037", "ab", "xx<abc|ab>xx"},
    {"(a|ab)(c|bcd)(d*)", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"(a|ab)(c|bcd)(d*)", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"(a|ab)(c|bcd)(d*)", "ac", true, true, "ac", 0, "ac", 1, "a\037c\037", "a", "<ac|a>"},
    {"(a|ab)(c|bcd)(d*)", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"(a|ab)(c|bcd)(d*)", "ab ab abc", false, true, "abc", 6, "abc", 1, "ab\037c\037", "ab", "ab ab <abc|ab>"},
    {"(a|ab)(c|bcd)(d*)", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"(a|ab)(c|bcd)(d*)", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"(a|ab)(c|bcd)(d*)", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"(a|ab)(c|bcd)(d*)", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"(a|ab)(c|bcd)(d*)", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"(a|ab)(c|bcd)(d*)", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"(a|ab)(c|bcd)(d*)", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"(a|ab)(c|bcd)(d*)", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"(a|ab)(c|bcd)(d*)", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"(a|ab)(c|bcd)(d*)", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"(a|ab)(c|bcd)(d*)", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"(a|ab)(c|bcd)(d*)", "abcd", true, true, "abcd", 0, "abcd", 1, "a\037bcd\037", "a", "<abcd|a>"},
    {"(a|ab)(c|bcd)(d*)", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"(a|ab)(c|bcd)(d*)", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"(a|ab)(c|bcd)(d*)", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"(a|ab)(c|bcd)(d*)", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"(?i)hello", "", false, false, "", -1, "", 0, "", "", ""},
    {"(?i)hello", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"(?i)hello", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"(?i)hello", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"(?i)hello", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"(?i)hello", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"(?i)hello", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"(?i)hello", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"(?i)hello", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"(?i)hello", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"(?i)hello", "Hello HELLO hello", false, true, "Hello", 0, "Hello\037HELLO\037hello", 3, "", "", "<Hello|> <HELLO|> <hello|>"},
    {"(?i)hello", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"(?i)hello", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"(?i)hello", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"(?i)hello", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"(?i)hello", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"(?i)hello", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"(?i)hello", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"(?i)hello", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"(?i)hello", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"(?i)hello", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"(?i)hello", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"(?i)hello", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"(?i)hello", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"[A-Z][a-z]+", "", false, false, "", -1, "", 0, "", "", ""},
    {"[A-Z][a-z]+", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"[A-Z][a-z]+", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"[A-Z][a-z]+", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"[A-Z][a-z]+", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"[A-Z][a-z]+", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"[A-Z][a-z]+", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"[A-Z][a-z]+", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"[A-Z][a-z]+", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"[A-Z][a-z]+", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"[A-Z][a-z]+", "Hello HELLO hello", false, true, "Hello", 0, "Hello", 1, "", "", "<Hello|> HELLO hello"},
    {"[A-Z][a-z]+", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"[A-Z][a-z]+", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"[A-Z][a-z]+", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"[A-Z][a-z]+", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"[A-Z][a-z]+", "A bC Dd", false, true, "Dd", 5, "Dd", 1, "", "", "A bC <Dd|>"},
    {"[A-Z][a-z]+", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"[A-Z][a-z]+", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"[A-Z][a-z]+", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"[A-Z][a-z]+", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"[A-Z][a-z]+", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"[A-Z][a-z]+", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"[A-Z][a-z]+", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"[A-Z][a-z]+", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"\\.", "", false, false, "", -1, "", 0, "", "", ""},
    {"\\.", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"\\.", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"\\.", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"\\.", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"\\.", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"\\.", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"\\.", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"\\.", "cat concat cat.", false, true, ".", 14, ".", 1, "", "", "cat concat cat<.|>"},
    {"\\.", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"\\.", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"\\.", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"\\.", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"\\.", "foo@bar.com, x@y.com", false, true, ".", 7, ".\037.", 2, "", "", "foo@bar<.|>com, x@y<.|>com"},
    {"\\.", "$12.50 and $3.99", false, true, ".", 3, ".\037.", 2, "", "", "$12<.|>50 and $3<.|>99"},
    {"\\.", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"\\.", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"\\.", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"\\.", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"\\.", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"\\.", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"\\.", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"\\.", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"\\.", "x.y", false, true, ".", 1, ".", 1, "", "", "x<.|>y"},
    {"[.]", "", false, false, "", -1, "", 0, "", "", ""},
    {"[.]", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"[.]", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"[.]", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"[.]", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"[.]", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"[.]", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"[.]", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"[.]", "cat concat cat.", false, true, ".", 14, ".", 1, "", "", "cat concat cat<.|>"},
    {"[.]", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"[.]", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"[.]", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"[.]", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"[.]", "foo@bar.com, x@y.com", false, true, ".", 7, ".\037.", 2, "", "", "foo@bar<.|>com, x@y<.|>com"},
    {"[.]", "$12.50 and $3.99", false, true, ".", 3, ".\037.", 2, "", "", "$12<.|>50 and $3<.|>99"},
    {"[.]", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"[.]", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"[.]", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"[.]", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"[.]", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"[.]", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"[.]", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"[.]", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"[.]", "x.y", false, true, ".", 1, ".", 1, "", "", "x<.|>y"},
    {"[\\]]", "", false, false, "", -1, "", 0, "", "", ""},
    {"[\\]]", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"[\\]]", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"[\\]]", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"[\\]]", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"[\\]]", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"[\\]]", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"[\\]]", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"[\\]]", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"[\\]]", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"[\\]]", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"[\\]]", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"[\\]]", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"[\\]]", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"[\\]]", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"[\\]]", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"[\\]]", "price [1] end]", false, true, "]", 8, "]\037]", 2, "", "", "price [1<]|> end<]|>"},
    {"[\\]]", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"[\\]]", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"[\\]]", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"[\\]]", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"[\\]]", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"[\\]]", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"[\\]]", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"[a\\-z]", "", false, false, "", -1, "", 0, "", "", ""},
    {"[a\\-z]", "abc", false, true, "a", 0, "a", 1, "", "", "<a|>bc"},
    {"[a\\-z]", "xxabcxx", false, true, "a", 2, "a", 1, "", "", "xx<a|>bcxx"},
    {"[a\\-z]", "aaa", false, true, "a", 0, "a\037a\037a", 3, "", "", "<a|><a|><a|>"},
    {"[a\\-z]", "aab", false, true, "a", 0, "a\037a", 2, "", "", "<a|><a|>b"},
    {"[a\\-z]", "ac", false, true, "a", 0, "a", 1, "", "", "<a|>c"},
    {"[a\\-z]", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"[a\\-z]", "ab ab abc", false, true, "a", 0, "a\037a\037a", 3, "", "", "<a|>b <a|>b <a|>bc"},
    {"[a\\-z]", "cat concat cat.", false, true, "a", 1, "a\037a\037a", 3, "", "", "c<a|>t conc<a|>t c<a|>t."},
    {"[a\\-z]", "12-345 6-7", false, true, "-", 2, "-\037-", 2, "", "", "12<-|>345 6<-|>7"},
    {"[a\\-z]", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"[a\\-z]", "a\nb", false, true, "a", 0, "a", 1, "", "", "<a|>\nb"},
    {"[a\\-z]", "<a><b>", false, true, "a", 1, "a", 1, "", "", "<<a|>><b>"},
    {"[a\\-z]", "foo@bar.com, x@y.com", false, true, "a", 5, "a", 1, "", "", "foo@b<a|>r.com, x@y.com"},
    {"[a\\-z]", "$12.50 and $3.99", false, true, "a", 7, "a", 1, "", "", "$12.50 <a|>nd $3.99"},
    {"[a\\-z]", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"[a\\-z]", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"[a\\-z]", "a-z", false, true, "a", 0, "a\037-\037z", 3, "", "", "<a|><-|><z|>"},
    {"[a\\-z]", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"[a\\-z]", "abcd", false, true, "a", 0, "a", 1, "", "", "<a|>bcd"},
    {"[a\\-z]", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"[a\\-z]", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"[a\\-z]", "ca", false, true, "a", 1, "a", 1, "", "", "c<a|>"},
    {"[a\\-z]", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"\\$\\d+\\.\\d\\d", "", false, false, "", -1, "", 0, "", "", ""},
    {"\\$\\d+\\.\\d\\d", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"\\$\\d+\\.\\d\\d", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"\\$\\d+\\.\\d\\d", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"\\$\\d+\\.\\d\\d", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"\\$\\d+\\.\\d\\d", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"\\$\\d+\\.\\d\\d", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"\\$\\d+\\.\\d\\d", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"\\$\\d+\\.\\d\\d", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"\\$\\d+\\.\\d\\d", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"\\$\\d+\\.\\d\\d", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"\\$\\d+\\.\\d\\d", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"\\$\\d+\\.\\d\\d", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"\\$\\d+\\.\\d\\d", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"\\$\\d+\\.\\d\\d", "$12.50 and $3.99", false, true, "$12.50", 0, "$12.50\037$3.99", 2, "", "", "<$12.50|> and <$3.99|>"},
    {"\\$\\d+\\.\\d\\d", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"\\$\\d+\\.\\d\\d", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"\\$\\d+\\.\\d\\d", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"\\$\\d+\\.\\d\\d", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"\\$\\d+\\.\\d\\d", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"\\$\\d+\\.\\d\\d", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"\\$\\d+\\.\\d\\d", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"\\$\\d+\\.\\d\\d", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"\\$\\d+\\.\\d\\d", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"(\\w+)@(\\w+)\\.com", "", false, false, "", -1, "", 0, "", "", ""},
    {"(\\w+)@(\\w+)\\.com", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"(\\w+)@(\\w+)\\.com", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"(\\w+)@(\\w+)\\.com", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"(\\w+)@(\\w+)\\.com", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"(\\w+)@(\\w+)\\.com", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"(\\w+)@(\\w+)\\.com", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"(\\w+)@(\\w+)\\.com", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"(\\w+)@(\\w+)\\.com", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"(\\w+)@(\\w+)\\.com", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"(\\w+)@(\\w+)\\.com", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"(\\w+)@(\\w+)\\.com", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"(\\w+)@(\\w+)\\.com", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"(\\w+)@(\\w+)\\.com", "foo@bar.com, x@y.com", false, true, "foo@bar.com", 0, "foo@bar.com\037x@y.com", 2, "foo\037bar", "foo", "<foo@bar.com|foo>, <x@y.com|x>"},
    {"(\\w+)@(\\w+)\\.com", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"(\\w+)@(\\w+)\\.com", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"(\\w+)@(\\w+)\\.com", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"(\\w+)@(\\w+)\\.com", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"(\\w+)@(\\w+)\\.com", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"(\\w+)@(\\w+)\\.com", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"(\\w+)@(\\w+)\\.com", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"(\\w+)@(\\w+)\\.com", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"(\\w+)@(\\w+)\\.com", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"(\\w+)@(\\w+)\\.com", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"^$", "", true, true, "", 0, "", 1, "", "", "<|>"},
    {"^$", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"^$", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"^$", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"^$", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"^$", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"^$", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"^$", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"^$", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"^$", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"^$", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"^$", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"^$", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"^$", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"^$", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"^$", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"^$", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"^$", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"^$", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"^$", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"^$", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"^$", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"^$", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"^$", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"", "", true, true, "", 0, "", 1, "", "", "<|>"},
    {"", "abc", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>b<|>c<|>"},
    {"", "xxabcxx", false, true, "", 0, "\037\037\037\037\037\037\037", 8, "", "", "<|>x<|>x<|>a<|>b<|>c<|>x<|>x<|>"},
    {"", "aaa", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>a<|>a<|>"},
    {"", "aab", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>a<|>b<|>"},
    {"", "ac", false, true, "", 0, "\037\037", 3, "", "", "<|>a<|>c<|>"},
    {"", "color colour", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037", 13, "", "", "<|>c<|>o<|>l<|>o<|>r<|> <|>c<|>o<|>l<|>o<|>u<|>r<|>"},
    {"", "ab ab abc", false, true, "", 0, "\037\037\037\037\037\037\037\037\037", 10, "", "", "<|>a<|>b<|> <|>a<|>b<|> <|>a<|>b<|>c<|>"},
    {"", "cat concat cat.", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 16, "", "", "<|>c<|>a<|>t<|> <|>c<|>o<|>n<|>c<|>a<|>t<|> <|>c<|>a<|>t<|>.<|>"},
    {"", "12-345 6-7", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037", 11, "", "", "<|>1<|>2<|>-<|>3<|>4<|>5<|> <|>6<|>-<|>7<|>"},
    {"", "Hello HELLO hello", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 18, "", "", "<|>H<|>e<|>l<|>l<|>o<|> <|>H<|>E<|>L<|>L<|>O<|> <|>h<|>e<|>l<|>l<|>o<|>"},
    {"", "a\nb", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>\n<|>b<|>"},
    {"", "<a><b>", false, true, "", 0, "\037\037\037\037\037\037", 7, "", "", "<|><<|>a<|>><|><<|>b<|>><|>"},
    {"", "foo@bar.com, x@y.com", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 21, "", "", "<|>f<|>o<|>o<|>@<|>b<|>a<|>r<|>.<|>c<|>o<|>m<|>,<|> <|>x<|>@<|>y<|>.<|>c<|>o<|>m<|>"},
    {"", "$12.50 and $3.99", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 17, "", "", "<|>$<|>1<|>2<|>.<|>5<|>0<|> <|>a<|>n<|>d<|> <|>$<|>3<|>.<|>9<|>9<|>"},
    {"", "A bC Dd", false, true, "", 0, "\037\037\037\037\037\037\037", 8, "", "", "<|>A<|> <|>b<|>C<|> <|>D<|>d<|>"},
    {"", "price [1] end]", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 15, "", "", "<|>p<|>r<|>i<|>c<|>e<|> <|>[<|>1<|>]<|> <|>e<|>n<|>d<|>]<|>"},
    {"", "a-z", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>-<|>z<|>"},
    {"", "line1\nline2\nline3", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 18, "", "", "<|>l<|>i<|>n<|>e<|>1<|>\n<|>l<|>i<|>n<|>e<|>2<|>\n<|>l<|>i<|>n<|>e<|>3<|>"},
    {"", "abcd", false, true, "", 0, "\037\037\037\037", 5, "", "", "<|>a<|>b<|>c<|>d<|>"},
    {"", "ééé ñé", false, true, "", 0, "\037\037\037\037\037\037", 7, "", "", "<|>é<|>é<|>é<|> <|>ñ<|>é<|>"},
    {"", "b", false, true, "", 0, "\037", 2, "", "", "<|>b<|>"},
    {"", "ca", false, true, "", 0, "\037\037", 3, "", "", "<|>c<|>a<|>"},
    {"", "x.y", false, true, "", 0, "\037\037\037", 4, "", "", "<|>x<|>.<|>y<|>"},
    {"(a)?b", "", false, false, "", -1, "", 0, "", "", ""},
    {"(a)?b", "abc", false, true, "ab", 0, "ab", 1, "a", "a", "<ab|a>c"},
    {"(a)?b", "xxabcxx", false, true, "ab", 2, "ab", 1, "a", "a", "xx<ab|a>cxx"},
    {"(a)?b", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"(a)?b", "aab", false, true, "ab", 1, "ab", 1, "a", "a", "a<ab|a>"},
    {"(a)?b", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"(a)?b", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"(a)?b", "ab ab abc", false, true, "ab", 0, "ab\037ab\037ab", 3, "a", "a", "<ab|a> <ab|a> <ab|a>c"},
    {"(a)?b", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"(a)?b", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"(a)?b", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"(a)?b", "a\nb", false, true, "b", 2, "b", 1, "", "", "a\n<b|>"},
    {"(a)?b", "<a><b>", false, true, "b", 4, "b", 1, "", "", "<a><<b|>>"},
    {"(a)?b", "foo@bar.com, x@y.com", false, true, "b", 4, "b", 1, "", "", "foo@<b|>ar.com, x@y.com"},
    {"(a)?b", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"(a)?b", "A bC Dd", false, true, "b", 2, "b", 1, "", "", "A <b|>C Dd"},
    {"(a)?b", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"(a)?b", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"(a)?b", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"(a)?b", "abcd", false, true, "ab", 0, "ab", 1, "a", "a", "<ab|a>cd"},
    {"(a)?b", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"(a)?b", "b", true, true, "b", 0, "b", 1, "", "", "<b|>"},
    {"(a)?b", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"(a)?b", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"(?m)^a", "", false, false, "", -1, "", 0, "", "", ""},
    {"(?m)^a", "abc", false, true, "a", 0, "a", 1, "", "", "<a|>bc"},
    {"(?m)^a", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"(?m)^a", "aaa", false, true, "a", 0, "a", 1, "", "", "<a|>aa"},
    {"(?m)^a", "aab", false, true, "a", 0, "a", 1, "", "", "<a|>ab"},
    {"(?m)^a", "ac", false, true, "a", 0, "a", 1, "", "", "<a|>c"},
    {"(?m)^a", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"(?m)^a", "ab ab abc", false, true, "a", 0, "a", 1, "", "", "<a|>b ab abc"},
    {"(?m)^a", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"(?m)^a", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"(?m)^a", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"(?m)^a", "a\nb", false, true, "a", 0, "a", 1, "", "", "<a|>\nb"},
    {"(?m)^a", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"(?m)^a", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"(?m)^a", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"(?m)^a", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"(?m)^a", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"(?m)^a", "a-z", false, true, "a", 0, "a", 1, "", "", "<a|>-z"},
    {"(?m)^a", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"(?m)^a", "abcd", false, true, "a", 0, "a", 1, "", "", "<a|>bcd"},
    {"(?m)^a", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"(?m)^a", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"(?m)^a", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"(?m)^a", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"(?s)a.b", "", false, false, "", -1, "", 0, "", "", ""},
    {"(?s)a.b", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"(?s)a.b", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"(?s)a.b", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"(?s)a.b", "aab", true, true, "aab", 0, "aab", 1, "", "", "<aab|>"},
    {"(?s)a.b", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"(?s)a.b", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"(?s)a.b", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"(?s)a.b", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"(?s)a.b", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"(?s)a.b", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"(?s)a.b", "a\nb", true, true, "a\nb", 0, "a\nb", 1, "", "", "<a\nb|>"},
    {"(?s)a.b", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"(?s)a.b", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"(?s)a.b", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"(?s)a.b", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"(?s)a.b", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"(?s)a.b", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"(?s)a.b", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"(?s)a.b", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"(?s)a.b", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"(?s)a.b", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"(?s)a.b", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"(?s)a.b", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"a.b", "", false, false, "", -1, "", 0, "", "", ""},
    {"a.b", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"a.b", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"a.b", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"a.b", "aab", true, true, "aab", 0, "aab", 1, "", "", "<aab|>"},
    {"a.b", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"a.b", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"a.b", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"a.b", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"a.b", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"a.b", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"a.b", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"a.b", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"a.b", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"a.b", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"a.b", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"a.b", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"a.b", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"a.b", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"a.b", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"a.b", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"a.b", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"a.b", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"a.b", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"(a|b)*c", "", false, false, "", -1, "", 0, "", "", ""},
    {"(a|b)*c", "abc", true, true, "abc", 0, "abc", 1, "b", "b", "<abc|b>"},
    {"(a|b)*c", "xxabcxx", false, true, "abc", 2, "abc", 1, "b", "b", "xx<abc|b>xx"},
    {"(a|b)*c", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"(a|b)*c", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"(a|b)*c", "ac", true, true, "ac", 0, "ac", 1, "a", "a", "<ac|a>"},
    {"(a|b)*c", "color colour", false, true, "c", 0, "c\037c", 2, "", "", "<c|>olor <c|>olour"},
    {"(a|b)*c", "ab ab abc", false, true, "abc", 6, "abc", 1, "b", "b", "ab ab <abc|b>"},
    {"(a|b)*c", "cat concat cat.", false, true, "c", 0, "c\037c\037c\037c", 4, "", "", "<c|>at <c|>on<c|>at <c|>at."},
    {"(a|b)*c", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"(a|b)*c", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"(a|b)*c", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"(a|b)*c", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"(a|b)*c", "foo@bar.com, x@y.com", false, true, "c", 8, "c\037c", 2, "", "", "foo@bar.<c|>om, x@y.<c|>om"},
    {"(a|b)*c", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"(a|b)*c", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"(a|b)*c", "price [1] end]", false, true, "c", 3, "c", 1, "", "", "pri<c|>e [1] end]"},
    {"(a|b)*c", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"(a|b)*c", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"(a|b)*c", "abcd", false, true, "abc", 0, "abc", 1, "b", "b", "<abc|b>d"},
    {"(a|b)*c", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"(a|b)*c", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"(a|b)*c", "ca", false, true, "c", 0, "c", 1, "", "", "<c|>a"},
    {"(a|b)*c", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"((a)(b))+", "", false, false, "", -1, "", 0, "", "", ""},
    {"((a)(b))+", "abc", false, true, "ab", 0, "ab", 1, "ab\037a\037b", "ab", "<ab|ab>c"},
    {"((a)(b))+", "xxabcxx", false, true, "ab", 2, "ab", 1, "ab\037a\037b", "ab", "xx<ab|ab>cxx"},
    {"((a)(b))+", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"((a)(b))+", "aab", false, true, "ab", 1, "ab", 1, "ab\037a\037b", "ab", "a<ab|ab>"},
    {"((a)(b))+", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"((a)(b))+", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"((a)(b))+", "ab ab abc", false, true, "ab", 0, "ab\037ab\037ab", 3, "ab\037a\037b", "ab", "<ab|ab> <ab|ab> <ab|ab>c"},
    {"((a)(b))+", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"((a)(b))+", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"((a)(b))+", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"((a)(b))+", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"((a)(b))+", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"((a)(b))+", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"((a)(b))+", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"((a)(b))+", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"((a)(b))+", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"((a)(b))+", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"((a)(b))+", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"((a)(b))+", "abcd", false, true, "ab", 0, "ab", 1, "ab\037a\037b", "ab", "<ab|ab>cd"},
    {"((a)(b))+", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"((a)(b))+", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"((a)(b))+", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"((a)(b))+", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"[\\d.]+", "", false, false, "", -1, "", 0, "", "", ""},
    {"[\\d.]+", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"[\\d.]+", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"[\\d.]+", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"[\\d.]+", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"[\\d.]+", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"[\\d.]+", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"[\\d.]+", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"[\\d.]+", "cat concat cat.", false, true, ".", 14, ".", 1, "", "", "cat concat cat<.|>"},
    {"[\\d.]+", "12-345 6-7", false, true, "12", 0, "12\037345\0376\0377", 4, "", "", "<12|>-<345|> <6|>-<7|>"},
    {"[\\d.]+", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"[\\d.]+", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"[\\d.]+", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"[\\d.]+", "foo@bar.com, x@y.com", false, true, ".", 7, ".\037.", 2, "", "", "foo@bar<.|>com, x@y<.|>com"},
    {"[\\d.]+", "$12.50 and $3.99", false, true, "12.50", 1, "12.50\0373.99", 2, "", "", "$<12.50|> and $<3.99|>"},
    {"[\\d.]+", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"[\\d.]+", "price [1] end]", false, true, "1", 7, "1", 1, "", "", "price [<1|>] end]"},
    {"[\\d.]+", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"[\\d.]+", "line1\nline2\nline3", false, true, "1", 4, "1\0372\0373", 3, "", "", "line<1|>\nline<2|>\nline<3|>"},
    {"[\\d.]+", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"[\\d.]+", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"[\\d.]+", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"[\\d.]+", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"[\\d.]+", "x.y", false, true, ".", 1, ".", 1, "", "", "x<.|>y"},
    {"[^\\s,]+", "", false, false, "", -1, "", 0, "", "", ""},
    {"[^\\s,]+", "abc", true, true, "abc", 0, "abc", 1, "", "", "<abc|>"},
    {"[^\\s,]+", "xxabcxx", true, true, "xxabcxx", 0, "xxabcxx", 1, "", "", "<xxabcxx|>"},
    {"[^\\s,]+", "aaa", true, true, "aaa", 0, "aaa", 1, "", "", "<aaa|>"},
    {"[^\\s,]+", "aab", true, true, "aab", 0, "aab", 1, "", "", "<aab|>"},
    {"[^\\s,]+", "ac", true, true, "ac", 0, "ac", 1, "", "", "<ac|>"},
    {"[^\\s,]+", "color colour", false, true, "color", 0, "color\037colour", 2, "", "", "<color|> <colour|>"},
    {"[^\\s,]+", "ab ab abc", false, true, "ab", 0, "ab\037ab\037abc", 3, "", "", "<ab|> <ab|> <abc|>"},
    {"[^\\s,]+", "cat concat cat.", false, true, "cat", 0, "cat\037concat\037cat.", 3, "", "", "<cat|> <concat|> <cat.|>"},
    {"[^\\s,]+", "12-345 6-7", false, true, "12-345", 0, "12-345\0376-7", 2, "", "", "<12-345|> <6-7|>"},
    {"[^\\s,]+", "Hello HELLO hello", false, true, "Hello", 0, "Hello\037HELLO\037hello", 3, "", "", "<Hello|> <HELLO|> <hello|>"},
    {"[^\\s,]+", "a\nb", false, true, "a", 0, "a\037b", 2, "", "", "<a|>\n<b|>"},
    {"[^\\s,]+", "<a><b>", true, true, "<a><b>", 0, "<a><b>", 1, "", "", "<<a><b>|>"},
    {"[^\\s,]+", "foo@bar.com, x@y.com", false, true, "foo@bar.com", 0, "foo@bar.com\037x@y.com", 2, "", "", "<foo@bar.com|>, <x@y.com|>"},
    {"[^\\s,]+", "$12.50 and $3.99", false, true, "$12.50", 0, "$12.50\037and\037$3.99", 3, "", "", "<$12.50|> <and|> <$3.99|>"},
    {"[^\\s,]+", "A bC Dd", false, true, "A", 0, "A\037bC\037Dd", 3, "", "", "<A|> <bC|> <Dd|>"},
    {"[^\\s,]+", "price [1] end]", false, true, "price", 0, "price\037[1]\037end]", 3, "", "", "<price|> <[1]|> <end]|>"},
    {"[^\\s,]+", "a-z", true, true, "a-z", 0, "a-z", 1, "", "", "<a-z|>"},
    {"[^\\s,]+", "line1\nline2\nline3", false, true, "line1", 0, "line1\037line2\037line3", 3, "", "", "<line1|>\n<line2|>\n<line3|>"},
    {"[^\\s,]+", "abcd", true, true, "abcd", 0, "abcd", 1, "", "", "<abcd|>"},
    {"[^\\s,]+", "ééé ñé", false, true, "ééé", 0, "ééé\037ñé", 2, "", "", "<ééé|> <ñé|>"},
    {"[^\\s,]+", "b", true, true, "b", 0, "b", 1, "", "", "<b|>"},
    {"[^\\s,]+", "ca", true, true, "ca", 0, "ca", 1, "", "", "<ca|>"},
    {"[^\\s,]+", "x.y", true, true, "x.y", 0, "x.y", 1, "", "", "<x.y|>"},
    {"ab*c", "", false, false, "", -1, "", 0, "", "", ""},
    {"ab*c", "abc", true, true, "abc", 0, "abc", 1, "", "", "<abc|>"},
    {"ab*c", "xxabcxx", false, true, "abc", 2, "abc", 1, "", "", "xx<abc|>xx"},
    {"ab*c", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"ab*c", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"ab*c", "ac", true, true, "ac", 0, "ac", 1, "", "", "<ac|>"},
    {"ab*c", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"ab*c", "ab ab abc", false, true, "abc", 6, "abc", 1, "", "", "ab ab <abc|>"},
    {"ab*c", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"ab*c", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"ab*c", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"ab*c", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"ab*c", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"ab*c", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"ab*c", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"ab*c", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"ab*c", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"ab*c", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"ab*c", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"ab*c", "abcd", false, true, "abc", 0, "abc", 1, "", "", "<abc|>d"},
    {"ab*c", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"ab*c", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"ab*c", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"ab*c", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"\\w+?@", "", false, false, "", -1, "", 0, "", "", ""},
    {"\\w+?@", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"\\w+?@", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"\\w+?@", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"\\w+?@", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"\\w+?@", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"\\w+?@", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"\\w+?@", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"\\w+?@", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"\\w+?@", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"\\w+?@", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"\\w+?@", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"\\w+?@", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"\\w+?@", "foo@bar.com, x@y.com", false, true, "foo@", 0, "foo@\037x@", 2, "", "", "<foo@|>bar.com, <x@|>y.com"},
    {"\\w+?@", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"\\w+?@", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"\\w+?@", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"\\w+?@", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"\\w+?@", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"\\w+?@", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"\\w+?@", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"\\w+?@", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"\\w+?@", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"\\w+?@", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"a{0}b", "", false, false, "", -1, "", 0, "", "", ""},
    {"a{0}b", "abc", false, true, "b", 1, "b", 1, "", "", "a<b|>c"},
    {"a{0}b", "xxabcxx", false, true, "b", 3, "b", 1, "", "", "xxa<b|>cxx"},
    {"a{0}b", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"a{0}b", "aab", false, true, "b", 2, "b", 1, "", "", "aa<b|>"},
    {"a{0}b", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"a{0}b", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"a{0}b", "ab ab abc", false, true, "b", 1, "b\037b\037b", 3, "", "", "a<b|> a<b|> a<b|>c"},
    {"a{0}b", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"a{0}b", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"a{0}b", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"a{0}b", "a\nb", false, true, "b", 2, "b", 1, "", "", "a\n<b|>"},
    {"a{0}b", "<a><b>", false, true, "b", 4, "b", 1, "", "", "<a><<b|>>"},
    {"a{0}b", "foo@bar.com, x@y.com", false, true, "b", 4, "b", 1, "", "", "foo@<b|>ar.com, x@y.com"},
    {"a{0}b", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"a{0}b", "A bC Dd", false, true, "b", 2, "b", 1, "", "", "A <b|>C Dd"},
    {"a{0}b", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"a{0}b", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"a{0}b", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"a{0}b", "abcd", false, true, "b", 1, "b", 1, "", "", "a<b|>cd"},
    {"a{0}b", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"a{0}b", "b", true, true, "b", 0, "b", 1, "", "", "<b|>"},
    {"a{0}b", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"a{0}b", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"(?:)", "", true, true, "", 0, "", 1, "", "", "<|>"},
    {"(?:)", "abc", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>b<|>c<|>"},
    {"(?:)", "xxabcxx", false, true, "", 0, "\037\037\037\037\037\037\037", 8, "", "", "<|>x<|>x<|>a<|>b<|>c<|>x<|>x<|>"},
    {"(?:)", "aaa", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>a<|>a<|>"},
    {"(?:)", "aab", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>a<|>b<|>"},
    {"(?:)", "ac", false, true, "", 0, "\037\037", 3, "", "", "<|>a<|>c<|>"},
    {"(?:)", "color colour", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037", 13, "", "", "<|>c<|>o<|>l<|>o<|>r<|> <|>c<|>o<|>l<|>o<|>u<|>r<|>"},
    {"(?:)", "ab ab abc", false, true, "", 0, "\037\037\037\037\037\037\037\037\037", 10, "", "", "<|>a<|>b<|> <|>a<|>b<|> <|>a<|>b<|>c<|>"},
    {"(?:)", "cat concat cat.", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 16, "", "", "<|>c<|>a<|>t<|> <|>c<|>o<|>n<|>c<|>a<|>t<|> <|>c<|>a<|>t<|>.<|>"},
    {"(?:)", "12-345 6-7", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037", 11, "", "", "<|>1<|>2<|>-<|>3<|>4<|>5<|> <|>6<|>-<|>7<|>"},
    {"(?:)", "Hello HELLO hello", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 18, "", "", "<|>H<|>e<|>l<|>l<|>o<|> <|>H<|>E<|>L<|>L<|>O<|> <|>h<|>e<|>l<|>l<|>o<|>"},
    {"(?:)", "a\nb", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>\n<|>b<|>"},
    {"(?:)", "<a><b>", false, true, "", 0, "\037\037\037\037\037\037", 7, "", "", "<|><<|>a<|>><|><<|>b<|>><|>"},
    {"(?:)", "foo@bar.com, x@y.com", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 21, "", "", "<|>f<|>o<|>o<|>@<|>b<|>a<|>r<|>.<|>c<|>o<|>m<|>,<|> <|>x<|>@<|>y<|>.<|>c<|>o<|>m<|>"},
    {"(?:)", "$12.50 and $3.99", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 17, "", "", "<|>$<|>1<|>2<|>.<|>5<|>0<|> <|>a<|>n<|>d<|> <|>$<|>3<|>.<|>9<|>9<|>"},
    {"(?:)", "A bC Dd", false, true, "", 0, "\037\037\037\037\037\037\037", 8, "", "", "<|>A<|> <|>b<|>C<|> <|>D<|>d<|>"},
    {"(?:)", "price [1] end]", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 15, "", "", "<|>p<|>r<|>i<|>c<|>e<|> <|>[<|>1<|>]<|> <|>e<|>n<|>d<|>]<|>"},
    {"(?:)", "a-z", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>-<|>z<|>"},
    {"(?:)", "line1\nline2\nline3", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 18, "", "", "<|>l<|>i<|>n<|>e<|>1<|>\n<|>l<|>i<|>n<|>e<|>2<|>\n<|>l<|>i<|>n<|>e<|>3<|>"},
    {"(?:)", "abcd", false, true, "", 0, "\037\037\037\037", 5, "", "", "<|>a<|>b<|>c<|>d<|>"},
    {"(?:)", "ééé ñé", false, true, "", 0, "\037\037\037\037\037\037", 7, "", "", "<|>é<|>é<|>é<|> <|>ñ<|>é<|>"},
    {"(?:)", "b", false, true, "", 0, "\037", 2, "", "", "<|>b<|>"},
    {"(?:)", "ca", false, true, "", 0, "\037\037", 3, "", "", "<|>c<|>a<|>"},
    {"(?:)", "x.y", false, true, "", 0, "\037\037\037", 4, "", "", "<|>x<|>.<|>y<|>"},
    {"[a-]", "", false, false, "", -1, "", 0, "", "", ""},
    {"[a-]", "abc", false, true, "a", 0, "a", 1, "", "", "<a|>bc"},
    {"[a-]", "xxabcxx", false, true, "a", 2, "a", 1, "", "", "xx<a|>bcxx"},
    {"[a-]", "aaa", false, true, "a", 0, "a\037a\037a", 3, "", "", "<a|><a|><a|>"},
    {"[a-]", "aab", false, true, "a", 0, "a\037a", 2, "", "", "<a|><a|>b"},
    {"[a-]", "ac", false, true, "a", 0, "a", 1, "", "", "<a|>c"},
    {"[a-]", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"[a-]", "ab ab abc", false, true, "a", 0, "a\037a\037a", 3, "", "", "<a|>b <a|>b <a|>bc"},
    {"[a-]", "cat concat cat.", false, true, "a", 1, "a\037a\037a", 3, "", "", "c<a|>t conc<a|>t c<a|>t."},
    {"[a-]", "12-345 6-7", false, true, "-", 2, "-\037-", 2, "", "", "12<-|>345 6<-|>7"},
    {"[a-]", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"[a-]", "a\nb", false, true, "a", 0, "a", 1, "", "", "<a|>\nb"},
    {"[a-]", "<a><b>", false, true, "a", 1, "a", 1, "", "", "<<a|>><b>"},
    {"[a-]", "foo@bar.com, x@y.com", false, true, "a", 5, "a", 1, "", "", "foo@b<a|>r.com, x@y.com"},
    {"[a-]", "$12.50 and $3.99", false, true, "a", 7, "a", 1, "", "", "$12.50 <a|>nd $3.99"},
    {"[a-]", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"[a-]", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"[a-]", "a-z", false, true, "a", 0, "a\037-", 2, "", "", "<a|><-|>z"},
    {"[a-]", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"[a-]", "abcd", false, true, "a", 0, "a", 1, "", "", "<a|>bcd"},
    {"[a-]", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"[a-]", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"[a-]", "ca", false, true, "a", 1, "a", 1, "", "", "c<a|>"},
    {"[a-]", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"[]a]", "", false, false, "", -1, "", 0, "", "", ""},
    {"[]a]", "abc", false, true, "a", 0, "a", 1, "", "", "<a|>bc"},
    {"[]a]", "xxabcxx", false, true, "a", 2, "a", 1, "", "", "xx<a|>bcxx"},
    {"[]a]", "aaa", false, true, "a", 0, "a\037a\037a", 3, "", "", "<a|><a|><a|>"},
    {"[]a]", "aab", false, true, "a", 0, "a\037a", 2, "", "", "<a|><a|>b"},
    {"[]a]", "ac", false, true, "a", 0, "a", 1, "", "", "<a|>c"},
    {"[]a]", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"[]a]", "ab ab abc", false, true, "a", 0, "a\037a\037a", 3, "", "", "<a|>b <a|>b <a|>bc"},
    {"[]a]", "cat concat cat.", false, true, "a", 1, "a\037a\037a", 3, "", "", "c<a|>t conc<a|>t c<a|>t."},
    {"[]a]", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"[]a]", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"[]a]", "a\nb", false, true, "a", 0, "a", 1, "", "", "<a|>\nb"},
    {"[]a]", "<a><b>", false, true, "a", 1, "a", 1, "", "", "<<a|>><b>"},
    {"[]a]", "foo@bar.com, x@y.com", false, true, "a", 5, "a", 1, "", "", "foo@b<a|>r.com, x@y.com"},
    {"[]a]", "$12.50 and $3.99", false, true, "a", 7, "a", 1, "", "", "$12.50 <a|>nd $3.99"},
    {"[]a]", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"[]a]", "price [1] end]", false, true, "]", 8, "]\037]", 2, "", "", "price [1<]|> end<]|>"},
    {"[]a]", "a-z", false, true, "a", 0, "a", 1, "", "", "<a|>-z"},
    {"[]a]", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"[]a]", "abcd", false, true, "a", 0, "a", 1, "", "", "<a|>bcd"},
    {"[]a]", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"[]a]", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"[]a]", "ca", false, true, "a", 1, "a", 1, "", "", "c<a|>"},
    {"[]a]", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"x|", "", true, true, "", 0, "", 1, "", "", "<|>"},
    {"x|", "abc", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>b<|>c<|>"},
    {"x|", "xxabcxx", false, true, "x", 0, "x\037x\037\037\037\037x\037x\037", 8, "", "", "<x|><x|><|>a<|>b<|>c<x|><x|><|>"},
    {"x|", "aaa", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>a<|>a<|>"},
    {"x|", "aab", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>a<|>b<|>"},
    {"x|", "ac", false, true, "", 0, "\037\037", 3, "", "", "<|>a<|>c<|>"},
    {"x|", "color colour", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037", 13, "", "", "<|>c<|>o<|>l<|>o<|>r<|> <|>c<|>o<|>l<|>o<|>u<|>r<|>"},
    {"x|", "ab ab abc", false, true, "", 0, "\037\037\037\037\037\037\037\037\037", 10, "", "", "<|>a<|>b<|> <|>a<|>b<|> <|>a<|>b<|>c<|>"},
    {"x|", "cat concat cat.", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 16, "", "", "<|>c<|>a<|>t<|> <|>c<|>o<|>n<|>c<|>a<|>t<|> <|>c<|>a<|>t<|>.<|>"},
    {"x|", "12-345 6-7", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037", 11, "", "", "<|>1<|>2<|>-<|>3<|>4<|>5<|> <|>6<|>-<|>7<|>"},
    {"x|", "Hello HELLO hello", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 18, "", "", "<|>H<|>e<|>l<|>l<|>o<|> <|>H<|>E<|>L<|>L<|>O<|> <|>h<|>e<|>l<|>l<|>o<|>"},
    {"x|", "a\nb", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>\n<|>b<|>"},
    {"x|", "<a><b>", false, true, "", 0, "\037\037\037\037\037\037", 7, "", "", "<|><<|>a<|>><|><<|>b<|>><|>"},
    {"x|", "foo@bar.com, x@y.com", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037x\037\037\037\037\037\037\037", 21, "", "", "<|>f<|>o<|>o<|>@<|>b<|>a<|>r<|>.<|>c<|>o<|>m<|>,<|> <x|><|>@<|>y<|>.<|>c<|>o<|>m<|>"},
    {"x|", "$12.50 and $3.99", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 17, "", "", "<|>$<|>1<|>2<|>.<|>5<|>0<|> <|>a<|>n<|>d<|> <|>$<|>3<|>.<|>9<|>9<|>"},
    {"x|", "A bC Dd", false, true, "", 0, "\037\037\037\037\037\037\037", 8, "", "", "<|>A<|> <|>b<|>C<|> <|>D<|>d<|>"},
    {"x|", "price [1] end]", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 15, "", "", "<|>p<|>r<|>i<|>c<|>e<|> <|>[<|>1<|>]<|> <|>e<|>n<|>d<|>]<|>"},
    {"x|", "a-z", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>-<|>z<|>"},
    {"x|", "line1\nline2\nline3", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 18, "", "", "<|>l<|>i<|>n<|>e<|>1<|>\n<|>l<|>i<|>n<|>e<|>2<|>\n<|>l<|>i<|>n<|>e<|>3<|>"},
    {"x|", "abcd", false, true, "", 0, "\037\037\037\037", 5, "", "", "<|>a<|>b<|>c<|>d<|>"},
    {"x|", "ééé ñé", false, true, "", 0, "\037\037\037\037\037\037", 7, "", "", "<|>é<|>é<|>é<|> <|>ñ<|>é<|>"},
    {"x|", "b", false, true, "", 0, "\037", 2, "", "", "<|>b<|>"},
    {"x|", "ca", false, true, "", 0, "\037\037", 3, "", "", "<|>c<|>a<|>"},
    {"x|", "x.y", false, true, "x", 0, "x\037\037\037", 4, "", "", "<x|><|>.<|>y<|>"},
    {"|x", "", true, true, "", 0, "", 1, "", "", "<|>"},
    {"|x", "abc", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>b<|>c<|>"},
    {"|x", "xxabcxx", false, true, "", 0, "\037x\037\037x\037\037\037\037\037x\037\037x\037", 12, "", "", "<|><x|><|><x|><|>a<|>b<|>c<|><x|><|><x|><|>"},
    {"|x", "aaa", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>a<|>a<|>"},
    {"|x", "aab", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>a<|>b<|>"},
    {"|x", "ac", false, true, "", 0, "\037\037", 3, "", "", "<|>a<|>c<|>"},
    {"|x", "color colour", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037", 13, "", "", "<|>c<|>o<|>l<|>o<|>r<|> <|>c<|>o<|>l<|>o<|>u<|>r<|>"},
    {"|x", "ab ab abc", false, true, "", 0, "\037\037\037\037\037\037\037\037\037", 10, "", "", "<|>a<|>b<|> <|>a<|>b<|> <|>a<|>b<|>c<|>"},
    {"|x", "cat concat cat.", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 16, "", "", "<|>c<|>a<|>t<|> <|>c<|>o<|>n<|>c<|>a<|>t<|> <|>c<|>a<|>t<|>.<|>"},
    {"|x", "12-345 6-7", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037", 11, "", "", "<|>1<|>2<|>-<|>3<|>4<|>5<|> <|>6<|>-<|>7<|>"},
    {"|x", "Hello HELLO hello", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 18, "", "", "<|>H<|>e<|>l<|>l<|>o<|> <|>H<|>E<|>L<|>L<|>O<|> <|>h<|>e<|>l<|>l<|>o<|>"},
    {"|x", "a\nb", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>\n<|>b<|>"},
    {"|x", "<a><b>", false, true, "", 0, "\037\037\037\037\037\037", 7, "", "", "<|><<|>a<|>><|><<|>b<|>><|>"},
    {"|x", "foo@bar.com, x@y.com", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037x\037\037\037\037\037\037\037", 22, "", "", "<|>f<|>o<|>o<|>@<|>b<|>a<|>r<|>.<|>c<|>o<|>m<|>,<|> <|><x|><|>@<|>y<|>.<|>c<|>o<|>m<|>"},
    {"|x", "$12.50 and $3.99", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 17, "", "", "<|>$<|>1<|>2<|>.<|>5<|>0<|> <|>a<|>n<|>d<|> <|>$<|>3<|>.<|>9<|>9<|>"},
    {"|x", "A bC Dd", false, true, "", 0, "\037\037\037\037\037\037\037", 8, "", "", "<|>A<|> <|>b<|>C<|> <|>D<|>d<|>"},
    {"|x", "price [1] end]", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 15, "", "", "<|>p<|>r<|>i<|>c<|>e<|> <|>[<|>1<|>]<|> <|>e<|>n<|>d<|>]<|>"},
    {"|x", "a-z", false, true, "", 0, "\037\037\037", 4, "", "", "<|>a<|>-<|>z<|>"},
    {"|x", "line1\nline2\nline3", false, true, "", 0, "\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037\037", 18, "", "", "<|>l<|>i<|>n<|>e<|>1<|>\n<|>l<|>i<|>n<|>e<|>2<|>\n<|>l<|>i<|>n<|>e<|>3<|>"},
    {"|x", "abcd", false, true, "", 0, "\037\037\037\037", 5, "", "", "<|>a<|>b<|>c<|>d<|>"},
    {"|x", "ééé ñé", false, true, "", 0, "\037\037\037\037\037\037", 7, "", "", "<|>é<|>é<|>é<|> <|>ñ<|>é<|>"},
    {"|x", "b", false, true, "", 0, "\037", 2, "", "", "<|>b<|>"},
    {"|x", "ca", false, true, "", 0, "\037\037", 3, "", "", "<|>c<|>a<|>"},
    {"|x", "x.y", false, true, "", 0, "\037x\037\037\037", 5, "", "", "<|><x|><|>.<|>y<|>"},
    {"(|a)b", "", false, false, "", -1, "", 0, "", "", ""},
    {"(|a)b", "abc", false, true, "ab", 0, "ab", 1, "a", "a", "<ab|a>c"},
    {"(|a)b", "xxabcxx", false, true, "ab", 2, "ab", 1, "a", "a", "xx<ab|a>cxx"},
    {"(|a)b", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"(|a)b", "aab", false, true, "ab", 1, "ab", 1, "a", "a", "a<ab|a>"},
    {"(|a)b", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"(|a)b", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"(|a)b", "ab ab abc", false, true, "ab", 0, "ab\037ab\037ab", 3, "a", "a", "<ab|a> <ab|a> <ab|a>c"},
    {"(|a)b", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"(|a)b", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"(|a)b", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"(|a)b", "a\nb", false, true, "b", 2, "b", 1, "", "", "a\n<b|>"},
    {"(|a)b", "<a><b>", false, true, "b", 4, "b", 1, "", "", "<a><<b|>>"},
    {"(|a)b", "foo@bar.com, x@y.com", false, true, "b", 4, "b", 1, "", "", "foo@<b|>ar.com, x@y.com"},
    {"(|a)b", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"(|a)b", "A bC Dd", false, true, "b", 2, "b", 1, "", "", "A <b|>C Dd"},
    {"(|a)b", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"(|a)b", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"(|a)b", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"(|a)b", "abcd", false, true, "ab", 0, "ab", 1, "a", "a", "<ab|a>cd"},
    {"(|a)b", "ééé ñé", false, false, "", -1, "", 0, "", "", "ééé ñé"},
    {"(|a)b", "b", true, true, "b", 0, "b", 1, "", "", "<b|>"},
    {"(|a)b", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"(|a)b", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"é+", "", false, false, "", -1, "", 0, "", "", ""},
    {"é+", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"é+", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"é+", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"é+", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"é+", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"é+", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"é+", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"é+", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"é+", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"é+", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"é+", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"é+", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"é+", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"é+", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"é+", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"é+", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"é+", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"é+", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"é+", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"é+", "ééé ñé", false, true, "ééé", 0, "ééé\037é", 2, "", "", "<ééé|> ñ<é|>"},
    {"é+", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"é+", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"é+", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {".é", "", false, false, "", -1, "", 0, "", "", ""},
    {".é", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {".é", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {".é", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {".é", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {".é", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {".é", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {".é", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {".é", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {".é", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {".é", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {".é", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {".é", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {".é", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {".é", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {".é", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {".é", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {".é", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {".é", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {".é", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {".é", "ééé ñé", false, true, "éé", 0, "éé\037ñé", 2, "", "", "<éé|>é <ñé|>"},
    {".é", "b", false, false, "", -1, "", 0, "", "", "b"},
    {".é", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {".é", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
    {"[é-ü]+", "", false, false, "", -1, "", 0, "", "", ""},
    {"[é-ü]+", "abc", false, false, "", -1, "", 0, "", "", "abc"},
    {"[é-ü]+", "xxabcxx", false, false, "", -1, "", 0, "", "", "xxabcxx"},
    {"[é-ü]+", "aaa", false, false, "", -1, "", 0, "", "", "aaa"},
    {"[é-ü]+", "aab", false, false, "", -1, "", 0, "", "", "aab"},
    {"[é-ü]+", "ac", false, false, "", -1, "", 0, "", "", "ac"},
    {"[é-ü]+", "color colour", false, false, "", -1, "", 0, "", "", "color colour"},
    {"[é-ü]+", "ab ab abc", false, false, "", -1, "", 0, "", "", "ab ab abc"},
    {"[é-ü]+", "cat concat cat.", false, false, "", -1, "", 0, "", "", "cat concat cat."},
    {"[é-ü]+", "12-345 6-7", false, false, "", -1, "", 0, "", "", "12-345 6-7"},
    {"[é-ü]+", "Hello HELLO hello", false, false, "", -1, "", 0, "", "", "Hello HELLO hello"},
    {"[é-ü]+", "a\nb", false, false, "", -1, "", 0, "", "", "a\nb"},
    {"[é-ü]+", "<a><b>", false, false, "", -1, "", 0, "", "", "<a><b>"},
    {"[é-ü]+", "foo@bar.com, x@y.com", false, false, "", -1, "", 0, "", "", "foo@bar.com, x@y.com"},
    {"[é-ü]+", "$12.50 and $3.99", false, false, "", -1, "", 0, "", "", "$12.50 and $3.99"},
    {"[é-ü]+", "A bC Dd", false, false, "", -1, "", 0, "", "", "A bC Dd"},
    {"[é-ü]+", "price [1] end]", false, false, "", -1, "", 0, "", "", "price [1] end]"},
    {"[é-ü]+", "a-z", false, false, "", -1, "", 0, "", "", "a-z"},
    {"[é-ü]+", "line1\nline2\nline3", false, false, "", -1, "", 0, "", "", "line1\nline2\nline3"},
    {"[é-ü]+", "abcd", false, false, "", -1, "", 0, "", "", "abcd"},
    {"[é-ü]+", "ééé ñé", false, true, "ééé", 0, "ééé\037ñé", 2, "", "", "<ééé|> <ñé|>"},
    {"[é-ü]+", "b", false, false, "", -1, "", 0, "", "", "b"},
    {"[é-ü]+", "ca", false, false, "", -1, "", 0, "", "", "ca"},
    {"[é-ü]+", "x.y", false, false, "", -1, "", 0, "", "", "x.y"},
  };
  auto join = [](const VS& v) { std::string s; for (std::size_t i = 0; i < v.size(); ++i) { if (i) s.push_back('\x1f'); s += v[i]; } return s; };
  for (const Row& r : rows) {
    ++scrub_test::checks();
    const bool ok = regex_match(r.text, r.pat) == r.full && regex_search(r.text, r.pat) == r.search && regex_find(r.text, r.pat) == r.first &&
                    regex_find_index(r.text, r.pat) == r.idx && join(regex_find_all(r.text, r.pat)) == r.all && regex_count(r.text, r.pat) == r.count &&
                    join(regex_groups(r.text, r.pat)) == r.groups && regex_group(r.text, r.pat, 1) == r.g1 && regex_replace(r.text, r.pat, "<$0|$1>") == r.sub;
    if (!ok) {
      ++scrub_test::failures();
      std::printf("  regex row failed: pat=[%s] text=[%s]\n    full %d/%d search %d/%d first [%s]/[%s] idx %lld/%ld\n    all [%s]/[%s] count %lld/%ld\n    groups [%s]/[%s] g1 [%s]/[%s]\n    sub [%s]/[%s]\n", r.pat, r.text,
                  (int)regex_match(r.text, r.pat), (int)r.full, (int)regex_search(r.text, r.pat), (int)r.search, regex_find(r.text, r.pat).c_str(), r.first,
                  (long long)regex_find_index(r.text, r.pat), r.idx, join(regex_find_all(r.text, r.pat)).c_str(), r.all, (long long)regex_count(r.text, r.pat), r.count,
                  join(regex_groups(r.text, r.pat)).c_str(), r.groups, regex_group(r.text, r.pat, 1).c_str(), r.g1, regex_replace(r.text, r.pat, "<$0|$1>").c_str(), r.sub);
    }
  }
}
TEST(regex_extras) {
  CHECK((regex_valid("(")) == false);
  CHECK((regex_match("a", "(")) == false);
  CHECK((regex_search("a", "(")) == false);
  EQS(regex_find("a", "("), "");
  EQI(regex_find_index("a", "("), -1);
  EQI(regex_count("a", "("), 0);
  EQS(regex_group("a", "(", 0), "");
  EQS(regex_replace("a", "(", "x"), "a");
  EQV(regex_find_all("a", "("), (VS{}));
  EQV(regex_groups("a", "("), (VS{}));
  EQV(regex_split("a", "("), (VS{"a"}));
  CHECK((regex_valid("(a")) == false);
  CHECK((regex_match("a", "(a")) == false);
  CHECK((regex_search("a", "(a")) == false);
  EQS(regex_find("a", "(a"), "");
  EQI(regex_find_index("a", "(a"), -1);
  EQI(regex_count("a", "(a"), 0);
  EQS(regex_group("a", "(a", 0), "");
  EQS(regex_replace("a", "(a", "x"), "a");
  EQV(regex_find_all("a", "(a"), (VS{}));
  EQV(regex_groups("a", "(a"), (VS{}));
  EQV(regex_split("a", "(a"), (VS{"a"}));
  CHECK((regex_valid("a)")) == false);
  CHECK((regex_match("a", "a)")) == false);
  CHECK((regex_search("a", "a)")) == false);
  EQS(regex_find("a", "a)"), "");
  EQI(regex_find_index("a", "a)"), -1);
  EQI(regex_count("a", "a)"), 0);
  EQS(regex_group("a", "a)", 0), "");
  EQS(regex_replace("a", "a)", "x"), "a");
  EQV(regex_find_all("a", "a)"), (VS{}));
  EQV(regex_groups("a", "a)"), (VS{}));
  EQV(regex_split("a", "a)"), (VS{"a"}));
  CHECK((regex_valid("[abc")) == false);
  CHECK((regex_match("a", "[abc")) == false);
  CHECK((regex_search("a", "[abc")) == false);
  EQS(regex_find("a", "[abc"), "");
  EQI(regex_find_index("a", "[abc"), -1);
  EQI(regex_count("a", "[abc"), 0);
  EQS(regex_group("a", "[abc", 0), "");
  EQS(regex_replace("a", "[abc", "x"), "a");
  EQV(regex_find_all("a", "[abc"), (VS{}));
  EQV(regex_groups("a", "[abc"), (VS{}));
  EQV(regex_split("a", "[abc"), (VS{"a"}));
  CHECK((regex_valid("*a")) == false);
  CHECK((regex_match("a", "*a")) == false);
  CHECK((regex_search("a", "*a")) == false);
  EQS(regex_find("a", "*a"), "");
  EQI(regex_find_index("a", "*a"), -1);
  EQI(regex_count("a", "*a"), 0);
  EQS(regex_group("a", "*a", 0), "");
  EQS(regex_replace("a", "*a", "x"), "a");
  EQV(regex_find_all("a", "*a"), (VS{}));
  EQV(regex_groups("a", "*a"), (VS{}));
  EQV(regex_split("a", "*a"), (VS{"a"}));
  CHECK((regex_valid("+")) == false);
  CHECK((regex_match("a", "+")) == false);
  CHECK((regex_search("a", "+")) == false);
  EQS(regex_find("a", "+"), "");
  EQI(regex_find_index("a", "+"), -1);
  EQI(regex_count("a", "+"), 0);
  EQS(regex_group("a", "+", 0), "");
  EQS(regex_replace("a", "+", "x"), "a");
  EQV(regex_find_all("a", "+"), (VS{}));
  EQV(regex_groups("a", "+"), (VS{}));
  EQV(regex_split("a", "+"), (VS{"a"}));
  CHECK((regex_valid("?")) == false);
  CHECK((regex_match("a", "?")) == false);
  CHECK((regex_search("a", "?")) == false);
  EQS(regex_find("a", "?"), "");
  EQI(regex_find_index("a", "?"), -1);
  EQI(regex_count("a", "?"), 0);
  EQS(regex_group("a", "?", 0), "");
  EQS(regex_replace("a", "?", "x"), "a");
  EQV(regex_find_all("a", "?"), (VS{}));
  EQV(regex_groups("a", "?"), (VS{}));
  EQV(regex_split("a", "?"), (VS{"a"}));
  CHECK((regex_valid("a{2,1}")) == false);
  CHECK((regex_match("a", "a{2,1}")) == false);
  CHECK((regex_search("a", "a{2,1}")) == false);
  EQS(regex_find("a", "a{2,1}"), "");
  EQI(regex_find_index("a", "a{2,1}"), -1);
  EQI(regex_count("a", "a{2,1}"), 0);
  EQS(regex_group("a", "a{2,1}", 0), "");
  EQS(regex_replace("a", "a{2,1}", "x"), "a");
  EQV(regex_find_all("a", "a{2,1}"), (VS{}));
  EQV(regex_groups("a", "a{2,1}"), (VS{}));
  EQV(regex_split("a", "a{2,1}"), (VS{"a"}));
  CHECK((regex_valid("(?=a)")) == false);
  CHECK((regex_match("a", "(?=a)")) == false);
  CHECK((regex_search("a", "(?=a)")) == false);
  EQS(regex_find("a", "(?=a)"), "");
  EQI(regex_find_index("a", "(?=a)"), -1);
  EQI(regex_count("a", "(?=a)"), 0);
  EQS(regex_group("a", "(?=a)", 0), "");
  EQS(regex_replace("a", "(?=a)", "x"), "a");
  EQV(regex_find_all("a", "(?=a)"), (VS{}));
  EQV(regex_groups("a", "(?=a)"), (VS{}));
  EQV(regex_split("a", "(?=a)"), (VS{"a"}));
  CHECK((regex_valid("\\1")) == false);
  CHECK((regex_match("a", "\\1")) == false);
  CHECK((regex_search("a", "\\1")) == false);
  EQS(regex_find("a", "\\1"), "");
  EQI(regex_find_index("a", "\\1"), -1);
  EQI(regex_count("a", "\\1"), 0);
  EQS(regex_group("a", "\\1", 0), "");
  EQS(regex_replace("a", "\\1", "x"), "a");
  EQV(regex_find_all("a", "\\1"), (VS{}));
  EQV(regex_groups("a", "\\1"), (VS{}));
  EQV(regex_split("a", "\\1"), (VS{"a"}));
  CHECK((regex_valid("(?<n>a)")) == false);
  CHECK((regex_match("a", "(?<n>a)")) == false);
  CHECK((regex_search("a", "(?<n>a)")) == false);
  EQS(regex_find("a", "(?<n>a)"), "");
  EQI(regex_find_index("a", "(?<n>a)"), -1);
  EQI(regex_count("a", "(?<n>a)"), 0);
  EQS(regex_group("a", "(?<n>a)", 0), "");
  EQS(regex_replace("a", "(?<n>a)", "x"), "a");
  EQV(regex_find_all("a", "(?<n>a)"), (VS{}));
  EQV(regex_groups("a", "(?<n>a)"), (VS{}));
  EQV(regex_split("a", "(?<n>a)"), (VS{"a"}));
  CHECK((regex_valid("\\")) == false);
  CHECK((regex_match("a", "\\")) == false);
  CHECK((regex_search("a", "\\")) == false);
  EQS(regex_find("a", "\\"), "");
  EQI(regex_find_index("a", "\\"), -1);
  EQI(regex_count("a", "\\"), 0);
  EQS(regex_group("a", "\\", 0), "");
  EQS(regex_replace("a", "\\", "x"), "a");
  EQV(regex_find_all("a", "\\"), (VS{}));
  EQV(regex_groups("a", "\\"), (VS{}));
  EQV(regex_split("a", "\\"), (VS{"a"}));
  CHECK((regex_valid("(?P<x>a)")) == false);
  CHECK((regex_match("a", "(?P<x>a)")) == false);
  CHECK((regex_search("a", "(?P<x>a)")) == false);
  EQS(regex_find("a", "(?P<x>a)"), "");
  EQI(regex_find_index("a", "(?P<x>a)"), -1);
  EQI(regex_count("a", "(?P<x>a)"), 0);
  EQS(regex_group("a", "(?P<x>a)", 0), "");
  EQS(regex_replace("a", "(?P<x>a)", "x"), "a");
  EQV(regex_find_all("a", "(?P<x>a)"), (VS{}));
  EQV(regex_groups("a", "(?P<x>a)"), (VS{}));
  EQV(regex_split("a", "(?P<x>a)"), (VS{"a"}));
  CHECK((regex_valid("a{1001}")) == false);
  CHECK((regex_match("a", "a{1001}")) == false);
  CHECK((regex_search("a", "a{1001}")) == false);
  EQS(regex_find("a", "a{1001}"), "");
  EQI(regex_find_index("a", "a{1001}"), -1);
  EQI(regex_count("a", "a{1001}"), 0);
  EQS(regex_group("a", "a{1001}", 0), "");
  EQS(regex_replace("a", "a{1001}", "x"), "a");
  EQV(regex_find_all("a", "a{1001}"), (VS{}));
  EQV(regex_groups("a", "a{1001}"), (VS{}));
  EQV(regex_split("a", "a{1001}"), (VS{"a"}));
  CHECK((regex_valid("\\q")) == false);
  CHECK((regex_match("a", "\\q")) == false);
  CHECK((regex_search("a", "\\q")) == false);
  EQS(regex_find("a", "\\q"), "");
  EQI(regex_find_index("a", "\\q"), -1);
  EQI(regex_count("a", "\\q"), 0);
  EQS(regex_group("a", "\\q", 0), "");
  EQS(regex_replace("a", "\\q", "x"), "a");
  EQV(regex_find_all("a", "\\q"), (VS{}));
  EQV(regex_groups("a", "\\q"), (VS{}));
  EQV(regex_split("a", "\\q"), (VS{"a"}));
  CHECK((regex_valid("[z-a]")) == false);
  CHECK((regex_match("a", "[z-a]")) == false);
  CHECK((regex_search("a", "[z-a]")) == false);
  EQS(regex_find("a", "[z-a]"), "");
  EQI(regex_find_index("a", "[z-a]"), -1);
  EQI(regex_count("a", "[z-a]"), 0);
  EQS(regex_group("a", "[z-a]", 0), "");
  EQS(regex_replace("a", "[z-a]", "x"), "a");
  EQV(regex_find_all("a", "[z-a]"), (VS{}));
  EQV(regex_groups("a", "[z-a]"), (VS{}));
  EQV(regex_split("a", "[z-a]"), (VS{"a"}));
  CHECK((regex_valid("(?x)a")) == false);
  CHECK((regex_match("a", "(?x)a")) == false);
  CHECK((regex_search("a", "(?x)a")) == false);
  EQS(regex_find("a", "(?x)a"), "");
  EQI(regex_find_index("a", "(?x)a"), -1);
  EQI(regex_count("a", "(?x)a"), 0);
  EQS(regex_group("a", "(?x)a", 0), "");
  EQS(regex_replace("a", "(?x)a", "x"), "a");
  EQV(regex_find_all("a", "(?x)a"), (VS{}));
  EQV(regex_groups("a", "(?x)a"), (VS{}));
  EQV(regex_split("a", "(?x)a"), (VS{"a"}));
  CHECK((regex_valid("a{")) == true);
  CHECK((regex_valid("a{x}")) == true);
  CHECK((regex_valid("{")) == true);
  CHECK((regex_valid("}")) == true);
  CHECK((regex_valid("]")) == true);
  CHECK((regex_valid("a{1,2")) == true);
  CHECK((regex_valid(".")) == true);
  CHECK((regex_valid("^")) == true);
  CHECK((regex_valid("$")) == true);
  CHECK((regex_valid("a|")) == true);
  CHECK((regex_valid("()")) == true);
  CHECK((regex_valid("(?:a)")) == true);
  CHECK((regex_valid("a{0,1000}")) == true);
  CHECK((regex_valid("\\.")) == true);
  CHECK((regex_valid("\\n")) == true);
  CHECK((regex_valid("[\\w]+")) == true);
  CHECK((regex_valid("(?i)abc")) == true);
  CHECK((regex_valid("(?ims)a.b")) == true);
  CHECK((regex_valid("\\/")) == true);
  { const std::string as(5000, 'a'); CHECK(!regex_match(as + "b", "(a*)*c")); CHECK(!regex_search(as, "(a|aa)+$b")); CHECK(regex_match(as, "(a|aa)+")); CHECK(!regex_match(as + "b", "(a|aa)+$")); }
  { const std::string as(30, 'a'); CHECK(!regex_match(as + "!", "(a+)+$")); CHECK(!regex_match(as + "!", "(a*)*$")); CHECK(regex_match(as, "(a?){30}a{30}")); }
  { std::string big(2000000, 'x'); CHECK(regex_count(big, "x") == 2000000); CHECK(regex_match(big, "x*")); CHECK(regex_find_index(big + "y", "y") == 2000000); }
  CHECK(!regex_search(std::string(40, 'a'), "a{1000}b{1000}"));
  EQS(regex_group("2024-03-15", "(\\d+)-(\\d+)-(\\d+)", 0), "2024-03-15");
  EQS(regex_group("2024-03-15", "(\\d+)-(\\d+)-(\\d+)", 2), "03");
  EQS(regex_group("2024-03-15", "(\\d+)-(\\d+)-(\\d+)", 3), "15");
  EQS(regex_group("2024-03-15", "(\\d+)-(\\d+)-(\\d+)", 4), "");
  EQS(regex_group("2024-03-15", "(\\d+)-(\\d+)-(\\d+)", -1), "");
  EQS(regex_group("xyz", "(\\d+)", 0), "");
  EQS(regex_group("ab", "(a)|(b)", 2), "");
  EQS(regex_replace("hello world", "o", "0"), "hell0 w0rld");
  EQS(regex_replace_first("hello world", "o", "0"), "hell0 world");
  EQS(regex_replace("2024-03-15", "(\\d+)-(\\d+)-(\\d+)", "$3/$2/$1"), "15/03/2024");
  EQS(regex_replace_first("2024-03-15", "(\\d+)-(\\d+)-(\\d+)", "$3/$2/$1"), "15/03/2024");
  EQS(regex_replace("aaa", "a*", "X"), "XX");
  EQS(regex_replace_first("aaa", "a*", "X"), "X");
  EQS(regex_replace("abc", "", "-"), "-a-b-c-");
  EQS(regex_replace_first("abc", "", "-"), "-abc");
  EQS(regex_replace("a.b.c", "\\.", "::"), "a::b::c");
  EQS(regex_replace_first("a.b.c", "\\.", "::"), "a::b.c");
  EQS(regex_replace("price 5", "(\\d)", "$$$1"), "price $5");
  EQS(regex_replace_first("price 5", "(\\d)", "$$$1"), "price $5");
  EQS(regex_replace("x", "(y)?x", "[$1]"), "[]");
  EQS(regex_replace_first("x", "(y)?x", "[$1]"), "[]");
  EQS(regex_replace("abc", "b", "$9"), "ac");
  EQS(regex_replace_first("abc", "b", "$9"), "ac");
  EQS(regex_replace("abc", "b", "$"), "a$c");
  EQS(regex_replace_first("abc", "b", "$"), "a$c");
  EQS(regex_replace("baac", "a*", "-"), "-b--c-");
  EQS(regex_replace_first("baac", "a*", "-"), "-baac");
  EQS(regex_replace("one two", "(\\w+) (\\w+)", "$2 $1"), "two one");
  EQS(regex_replace_first("one two", "(\\w+) (\\w+)", "$2 $1"), "two one");
  EQS(regex_replace("aaa", "a", "$0$0"), "aaaaaa");
  EQS(regex_replace_first("aaa", "a", "$0$0"), "aaaa");
  EQS(regex_replace("", "a*", "Z"), "Z");
  EQS(regex_replace_first("", "a*", "Z"), "Z");
  EQS(regex_replace("héllo", "é", "e"), "hello");
  EQS(regex_replace_first("héllo", "é", "e"), "hello");
  EQV(regex_split("a1b22c333d", "\\d+"), (VS{"a", "b", "c", "d"}));
  EQV(regex_split("a, b;c", "[,;]\\s*"), (VS{"a", "b", "c"}));
  EQV(regex_split("abc", "x"), (VS{"abc"}));
  EQV(regex_split("", "x"), (VS{""}));
  EQV(regex_split("a--b", "-"), (VS{"a", "", "b"}));
  EQV(regex_split("abc", ""), (VS{"abc"}));
  EQV(regex_split("  a  b ", "\\s+"), (VS{"", "a", "b", ""}));
  EQV(regex_split("a1b", "\\d"), (VS{"a", "b"}));
  EQV(regex_split("é,ñ", ","), (VS{"é", "ñ"}));
  EQS(regex_escape("a.b*c"), "a\\.b\\*c");
  EQS(regex_escape("(x)[y]{z}"), "\\(x\\)\\[y\\]\\{z\\}");
  EQS(regex_escape(""), "");
  EQS(regex_escape("a|b^$+?-\\"), "a\\|b\\^\\$\\+\\?\\-\\\\");
  CHECK((regex_match("a.b*c", regex_escape("a.b*c"))) == true);
  CHECK((regex_match("(x)[y]{z}", regex_escape("(x)[y]{z}"))) == true);
  CHECK((regex_match("1+1=2?", regex_escape("1+1=2?"))) == true);
  CHECK((regex_match("a|b", regex_escape("a|b"))) == true);
  CHECK((regex_match("\\d", regex_escape("\\d"))) == true);
  CHECK((regex_match("^$", regex_escape("^$"))) == true);
  CHECK((regex_match("[]", regex_escape("[]"))) == true);
  CHECK((regex_match("x-y", regex_escape("x-y"))) == true);
  CHECK((regex_match("é.è", regex_escape("é.è"))) == true);
  EQS(regex_find("abc", "(?i)B"), "b");
  CHECK((regex_match("ÉCOLE", "(?i)école")) == true);
  CHECK((regex_match("Straße", "(?i)stra.e")) == true);
  CHECK((regex_match("a\nb", "a.b")) == false);
  CHECK((regex_match("a\nb", "(?s)a.b")) == true);
  EQI(regex_count("x\ny\nz", "(?m)^."), 3);
  EQI(regex_count("x\ny\nz", "^."), 1);
  CHECK((regex_search("abc", "\\bb")) == false);
  CHECK((regex_search("a b", "\\bb\\b")) == true);
  CHECK((regex_search("日本", "\\b")) == false);
  EQS(regex_find("ab12cd", "[[:alpha:]]+"), "");
  CHECK(regex_find("abc", "").empty() && regex_find_index("abc", "") == 0 && regex_count("abc", "") == 4);
  CHECK(regex_find_all("baac", "a*") == (VS{"", "aa", "", ""}));
}
TEST(edit_distances) {
  EQI(levenshtein("kitten", "sitting"), 3);
  EQI(osa_distance("kitten", "sitting"), 3);
  EQI(damerau_levenshtein("kitten", "sitting"), 3);
  CHECK_NEAR(similarity_ratio("kitten", "sitting"), 0.5714285714285714, 1e-12);
  EQI(levenshtein("", "abc"), 3);
  EQI(osa_distance("", "abc"), 3);
  EQI(damerau_levenshtein("", "abc"), 3);
  CHECK_NEAR(similarity_ratio("", "abc"), 0.0, 1e-12);
  EQI(levenshtein("abc", ""), 3);
  EQI(osa_distance("abc", ""), 3);
  EQI(damerau_levenshtein("abc", ""), 3);
  CHECK_NEAR(similarity_ratio("abc", ""), 0.0, 1e-12);
  EQI(levenshtein("", ""), 0);
  EQI(osa_distance("", ""), 0);
  EQI(damerau_levenshtein("", ""), 0);
  EQI(levenshtein("flaw", "lawn"), 2);
  EQI(osa_distance("flaw", "lawn"), 2);
  EQI(damerau_levenshtein("flaw", "lawn"), 2);
  CHECK_NEAR(similarity_ratio("flaw", "lawn"), 0.5, 1e-12);
  EQI(levenshtein("saturday", "sunday"), 3);
  EQI(osa_distance("saturday", "sunday"), 3);
  EQI(damerau_levenshtein("saturday", "sunday"), 3);
  CHECK_NEAR(similarity_ratio("saturday", "sunday"), 0.625, 1e-12);
  EQI(levenshtein("ca", "abc"), 3);
  EQI(osa_distance("ca", "abc"), 3);
  EQI(damerau_levenshtein("ca", "abc"), 2);
  CHECK_NEAR(similarity_ratio("ca", "abc"), 0.0, 1e-12);
  EQI(levenshtein("abcdef", "badcfe"), 4);
  EQI(osa_distance("abcdef", "badcfe"), 3);
  EQI(damerau_levenshtein("abcdef", "badcfe"), 3);
  CHECK_NEAR(similarity_ratio("abcdef", "badcfe"), 0.33333333333333337, 1e-12);
  EQI(levenshtein("héllo", "hello"), 1);
  EQI(osa_distance("héllo", "hello"), 1);
  EQI(damerau_levenshtein("héllo", "hello"), 1);
  CHECK_NEAR(similarity_ratio("héllo", "hello"), 0.8, 1e-12);
  EQI(levenshtein("日本語", "日本"), 1);
  EQI(osa_distance("日本語", "日本"), 1);
  EQI(damerau_levenshtein("日本語", "日本"), 1);
  CHECK_NEAR(similarity_ratio("日本語", "日本"), 0.6666666666666667, 1e-12);
  EQI(levenshtein("same", "same"), 0);
  EQI(osa_distance("same", "same"), 0);
  EQI(damerau_levenshtein("same", "same"), 0);
  CHECK_NEAR(similarity_ratio("same", "same"), 1.0, 1e-12);
  EQI(levenshtein("intention", "execution"), 5);
  EQI(osa_distance("intention", "execution"), 5);
  EQI(damerau_levenshtein("intention", "execution"), 5);
  CHECK_NEAR(similarity_ratio("intention", "execution"), 0.4444444444444444, 1e-12);
  EQI(levenshtein("a", "b"), 1);
  EQI(osa_distance("a", "b"), 1);
  EQI(damerau_levenshtein("a", "b"), 1);
  CHECK_NEAR(similarity_ratio("a", "b"), 0.0, 1e-12);
  EQI(levenshtein("ab", "ba"), 2);
  EQI(osa_distance("ab", "ba"), 1);
  EQI(damerau_levenshtein("ab", "ba"), 1);
  CHECK_NEAR(similarity_ratio("ab", "ba"), 0.0, 1e-12);
  EQI(levenshtein("abcd", "acbd"), 2);
  EQI(osa_distance("abcd", "acbd"), 1);
  EQI(damerau_levenshtein("abcd", "acbd"), 1);
  CHECK_NEAR(similarity_ratio("abcd", "acbd"), 0.5, 1e-12);
  EQI(levenshtein("rosettacode", "raisethysword"), 8);
  EQI(osa_distance("rosettacode", "raisethysword"), 8);
  EQI(damerau_levenshtein("rosettacode", "raisethysword"), 8);
  CHECK_NEAR(similarity_ratio("rosettacode", "raisethysword"), 0.3846153846153846, 1e-12);
  EQI(levenshtein("ñandú", "nandu"), 2);
  EQI(osa_distance("ñandú", "nandu"), 2);
  EQI(damerau_levenshtein("ñandú", "nandu"), 2);
  CHECK_NEAR(similarity_ratio("ñandú", "nandu"), 0.6, 1e-12);
  EQI(levenshtein("b", "bbbbbbbb"), 7);
  EQI(osa_distance("b", "bbbbbbbb"), 7);
  EQI(damerau_levenshtein("b", "bbbbbbbb"), 7);
  CHECK_NEAR(similarity_ratio("b", "bbbbbbbb"), 0.125, 1e-12);
  EQI(levenshtein("bdaaa", "abaad"), 3);
  EQI(osa_distance("bdaaa", "abaad"), 3);
  EQI(damerau_levenshtein("bdaaa", "abaad"), 3);
  CHECK_NEAR(similarity_ratio("bdaaa", "abaad"), 0.4, 1e-12);
  EQI(levenshtein("abadaa", "ada"), 3);
  EQI(osa_distance("abadaa", "ada"), 3);
  EQI(damerau_levenshtein("abadaa", "ada"), 3);
  CHECK_NEAR(similarity_ratio("abadaa", "ada"), 0.5, 1e-12);
  EQI(levenshtein("abc", "bacbab"), 4);
  EQI(osa_distance("abc", "bacbab"), 4);
  EQI(damerau_levenshtein("abc", "bacbab"), 4);
  CHECK_NEAR(similarity_ratio("abc", "bacbab"), 0.33333333333333337, 1e-12);
  EQI(levenshtein("aaabd", "dcddccbb"), 7);
  EQI(osa_distance("aaabd", "dcddccbb"), 7);
  EQI(damerau_levenshtein("aaabd", "dcddccbb"), 7);
  CHECK_NEAR(similarity_ratio("aaabd", "dcddccbb"), 0.125, 1e-12);
  EQI(levenshtein("acd", "dcaad"), 3);
  EQI(osa_distance("acd", "dcaad"), 3);
  EQI(damerau_levenshtein("acd", "dcaad"), 3);
  CHECK_NEAR(similarity_ratio("acd", "dcaad"), 0.4, 1e-12);
  EQI(levenshtein("cb", "daacccd"), 6);
  EQI(osa_distance("cb", "daacccd"), 6);
  EQI(damerau_levenshtein("cb", "daacccd"), 6);
  CHECK_NEAR(similarity_ratio("cb", "daacccd"), 0.1428571428571429, 1e-12);
  EQI(levenshtein("daacdaacd", "dcad"), 5);
  EQI(osa_distance("daacdaacd", "dcad"), 5);
  EQI(damerau_levenshtein("daacdaacd", "dcad"), 5);
  CHECK_NEAR(similarity_ratio("daacdaacd", "dcad"), 0.4444444444444444, 1e-12);
  EQI(levenshtein("badab", "bbdd"), 3);
  EQI(osa_distance("badab", "bbdd"), 3);
  EQI(damerau_levenshtein("badab", "bbdd"), 3);
  CHECK_NEAR(similarity_ratio("badab", "bbdd"), 0.4, 1e-12);
  EQI(levenshtein("abddcbd", "cdcdbbab"), 6);
  EQI(osa_distance("abddcbd", "cdcdbbab"), 6);
  EQI(damerau_levenshtein("abddcbd", "cdcdbbab"), 6);
  CHECK_NEAR(similarity_ratio("abddcbd", "cdcdbbab"), 0.25, 1e-12);
  EQI(levenshtein("bb", ""), 2);
  EQI(osa_distance("bb", ""), 2);
  EQI(damerau_levenshtein("bb", ""), 2);
  CHECK_NEAR(similarity_ratio("bb", ""), 0.0, 1e-12);
  EQI(levenshtein("bccabdc", "cbaddddda"), 7);
  EQI(osa_distance("bccabdc", "cbaddddda"), 7);
  EQI(damerau_levenshtein("bccabdc", "cbaddddda"), 7);
  CHECK_NEAR(similarity_ratio("bccabdc", "cbaddddda"), 0.2222222222222222, 1e-12);
  EQI(levenshtein("dababdb", "c"), 7);
  EQI(osa_distance("dababdb", "c"), 7);
  EQI(damerau_levenshtein("dababdb", "c"), 7);
  CHECK_NEAR(similarity_ratio("dababdb", "c"), 0.0, 1e-12);
  EQI(levenshtein("aaabacaab", "dbcccdaad"), 7);
  EQI(osa_distance("aaabacaab", "dbcccdaad"), 7);
  EQI(damerau_levenshtein("aaabacaab", "dbcccdaad"), 7);
  CHECK_NEAR(similarity_ratio("aaabacaab", "dbcccdaad"), 0.2222222222222222, 1e-12);
  EQI(levenshtein("ddcabac", "dbab"), 4);
  EQI(osa_distance("ddcabac", "dbab"), 4);
  EQI(damerau_levenshtein("ddcabac", "dbab"), 4);
  CHECK_NEAR(similarity_ratio("ddcabac", "dbab"), 0.4285714285714286, 1e-12);
  EQI(levenshtein("cbacaccb", "bcbbb"), 5);
  EQI(osa_distance("cbacaccb", "bcbbb"), 5);
  EQI(damerau_levenshtein("cbacaccb", "bcbbb"), 5);
  CHECK_NEAR(similarity_ratio("cbacaccb", "bcbbb"), 0.375, 1e-12);
  EQI(levenshtein("bbdcaa", "dcbc"), 4);
  EQI(osa_distance("bbdcaa", "dcbc"), 4);
  EQI(damerau_levenshtein("bbdcaa", "dcbc"), 4);
  CHECK_NEAR(similarity_ratio("bbdcaa", "dcbc"), 0.33333333333333337, 1e-12);
  EQI(levenshtein("ccababd", "cbd"), 4);
  EQI(osa_distance("ccababd", "cbd"), 4);
  EQI(damerau_levenshtein("ccababd", "cbd"), 4);
  CHECK_NEAR(similarity_ratio("ccababd", "cbd"), 0.4285714285714286, 1e-12);
  EQI(levenshtein("adcaadbdb", "caddda"), 5);
  EQI(osa_distance("adcaadbdb", "caddda"), 5);
  EQI(damerau_levenshtein("adcaadbdb", "caddda"), 5);
  CHECK_NEAR(similarity_ratio("adcaadbdb", "caddda"), 0.4444444444444444, 1e-12);
  EQI(levenshtein("bb", ""), 2);
  EQI(osa_distance("bb", ""), 2);
  EQI(damerau_levenshtein("bb", ""), 2);
  CHECK_NEAR(similarity_ratio("bb", ""), 0.0, 1e-12);
  EQI(levenshtein("db", "dcbbaaabd"), 7);
  EQI(osa_distance("db", "dcbbaaabd"), 7);
  EQI(damerau_levenshtein("db", "dcbbaaabd"), 7);
  CHECK_NEAR(similarity_ratio("db", "dcbbaaabd"), 0.2222222222222222, 1e-12);
  EQI(levenshtein("bac", "cbc"), 2);
  EQI(osa_distance("bac", "cbc"), 2);
  EQI(damerau_levenshtein("bac", "cbc"), 2);
  CHECK_NEAR(similarity_ratio("bac", "cbc"), 0.33333333333333337, 1e-12);
  EQI(levenshtein("dbac", "dbbadba"), 4);
  EQI(osa_distance("dbac", "dbbadba"), 4);
  EQI(damerau_levenshtein("dbac", "dbbadba"), 4);
  CHECK_NEAR(similarity_ratio("dbac", "dbbadba"), 0.4285714285714286, 1e-12);
  EQI(levenshtein("bb", "aacdaab"), 6);
  EQI(osa_distance("bb", "aacdaab"), 6);
  EQI(damerau_levenshtein("bb", "aacdaab"), 6);
  CHECK_NEAR(similarity_ratio("bb", "aacdaab"), 0.1428571428571429, 1e-12);
  EQI(levenshtein("caa", "daadcbcd"), 6);
  EQI(osa_distance("caa", "daadcbcd"), 6);
  EQI(damerau_levenshtein("caa", "daadcbcd"), 6);
  CHECK_NEAR(similarity_ratio("caa", "daadcbcd"), 0.25, 1e-12);
  EQI(levenshtein("dbcbdbda", "dcabda"), 3);
  EQI(osa_distance("dbcbdbda", "dcabda"), 3);
  EQI(damerau_levenshtein("dbcbdbda", "dcabda"), 3);
  CHECK_NEAR(similarity_ratio("dbcbdbda", "dcabda"), 0.625, 1e-12);
  CHECK_NEAR(similarity_ratio("", ""), 1.0, 1e-12);
  EQI(hamming_text("karolin", "kathrin"), 3);
  EQI(hamming_text("1011101", "1001001"), 2);
  EQI(hamming_text("abc", "ab"), -1);
  EQI(hamming_text("", ""), 0);
  EQI(hamming_text("héllo", "hallo"), 1);
  EQI(hamming_text("abc", "abc"), 0);
}
TEST(jaro_dice_lcs) {
  CHECK_NEAR(jaro("MARTHA", "MARHTA"), 0.9444444444444445, 1e-12);
  CHECK_NEAR(jaro_winkler("MARTHA", "MARHTA"), 0.9611111111111111, 1e-12);
  CHECK_NEAR(jaro("DIXON", "DICKSONX"), 0.7666666666666666, 1e-12);
  CHECK_NEAR(jaro_winkler("DIXON", "DICKSONX"), 0.8133333333333332, 1e-12);
  CHECK_NEAR(jaro("JELLYFISH", "SMELLYFISH"), 0.8962962962962964, 1e-12);
  CHECK_NEAR(jaro_winkler("JELLYFISH", "SMELLYFISH"), 0.8962962962962964, 1e-12);
  CHECK_NEAR(jaro("abc", "xyz"), 0.0, 1e-12);
  CHECK_NEAR(jaro_winkler("abc", "xyz"), 0.0, 1e-12);
  CHECK_NEAR(jaro("", ""), 1.0, 1e-12);
  CHECK_NEAR(jaro_winkler("", ""), 1.0, 1e-12);
  CHECK_NEAR(jaro("a", ""), 0.0, 1e-12);
  CHECK_NEAR(jaro_winkler("a", ""), 0.0, 1e-12);
  CHECK_NEAR(jaro("a", "a"), 1.0, 1e-12);
  CHECK_NEAR(jaro_winkler("a", "a"), 1.0, 1e-12);
  CHECK_NEAR(jaro("CRATE", "TRACE"), 0.7333333333333334, 1e-12);
  CHECK_NEAR(jaro_winkler("CRATE", "TRACE"), 0.7333333333333334, 1e-12);
  CHECK_NEAR(jaro("hello", "hallo"), 0.8666666666666667, 1e-12);
  CHECK_NEAR(jaro_winkler("hello", "hallo"), 0.88, 1e-12);
  CHECK_NEAR(jaro("prefix", "prefixes"), 0.9166666666666666, 1e-12);
  CHECK_NEAR(jaro_winkler("prefix", "prefixes"), 0.95, 1e-12);
  CHECK_NEAR(jaro("héllo", "hello"), 0.8666666666666667, 1e-12);
  CHECK_NEAR(jaro_winkler("héllo", "hello"), 0.88, 1e-12);
  CHECK_NEAR(jaro("ab", "ba"), 0.0, 1e-12);
  CHECK_NEAR(jaro_winkler("ab", "ba"), 0.0, 1e-12);
  CHECK_NEAR(jaro("duane", "dwayne"), 0.8222222222222223, 1e-12);
  CHECK_NEAR(jaro_winkler("duane", "dwayne"), 0.8400000000000001, 1e-12);
  CHECK_NEAR(jaro("trace", "trace "), 0.9444444444444445, 1e-12);
  CHECK_NEAR(jaro_winkler("trace", "trace "), 0.9666666666666667, 1e-12);
  CHECK_NEAR(jaro("MARTHA", "MARHTA"), 0.9444444444444445, 1e-12);
  CHECK_NEAR(jaro_winkler("MARTHA", "MARHTA"), 0.9611111111111111, 1e-12);
  CHECK_NEAR(jaro_winkler("DIXON", "DICKSONX"), 0.8133333333333332, 1e-12);
  CHECK_NEAR(jaro("DIXON", "DICKSONX"), 0.7666666666666667, 1e-12);
  CHECK_NEAR(jaro_winkler("MARTHA", "MARHTA", 0.2), 0.9777777777777779, 1e-12);
  CHECK_NEAR(jaro_winkler("MARTHA", "MARHTA", 0), 0.9444444444444445, 1e-12);
  CHECK_NAN(jaro_winkler("a", "a", 0.5));
  CHECK_NAN(jaro_winkler("a", "a", -0.1));
  CHECK_NEAR(dice_coefficient("night", "nacht"), 0.25, 1e-12);
  CHECK_NEAR(dice_coefficient("healed", "sealed"), 0.8, 1e-12);
  CHECK_NEAR(dice_coefficient("abc", "abc"), 1.0, 1e-12);
  CHECK_NEAR(dice_coefficient("a", "a"), 1.0, 1e-12);
  CHECK_NEAR(dice_coefficient("a", "b"), 0.0, 1e-12);
  CHECK_NEAR(dice_coefficient("", ""), 1.0, 1e-12);
  CHECK_NEAR(dice_coefficient("abcd", "wxyz"), 0.0, 1e-12);
  CHECK_NEAR(dice_coefficient("aaaa", "aa"), 0.5, 1e-12);
  CHECK_NEAR(dice_coefficient("héllo", "hello"), 0.5, 1e-12);
  CHECK_NEAR(dice_coefficient("context", "contact"), 0.5, 1e-12);
  EQI(lcs_length("AGGTAB", "GXTXAYB"), 4);
  EQS(longest_common_substring("AGGTAB", "GXTXAYB"), "A");
  EQI(lcs_length("abcdxyz", "xyzabcd"), 4);
  EQS(longest_common_substring("abcdxyz", "xyzabcd"), "abcd");
  EQI(lcs_length("ABABC", "BABCA"), 4);
  EQS(longest_common_substring("ABABC", "BABCA"), "BABC");
  EQI(lcs_length("abc", "xyz"), 0);
  EQS(longest_common_substring("abc", "xyz"), "");
  EQI(lcs_length("", "abc"), 0);
  EQS(longest_common_substring("", "abc"), "");
  EQI(lcs_length("日本語テキスト", "本語テ"), 3);
  EQS(longest_common_substring("日本語テキスト", "本語テ"), "本語テ");
  EQI(lcs_length("banana", "ananas"), 5);
  EQS(longest_common_substring("banana", "ananas"), "anana");
  EQI(lcs_length("same", "same"), 4);
  EQS(longest_common_substring("same", "same"), "same");
  EQS(common_prefix("prefix_one", "prefix_two"), "prefix_");
  EQS(common_suffix("prefix_one", "prefix_two"), "");
  EQS(common_prefix("abc", "xyz"), "");
  EQS(common_suffix("abc", "xyz"), "");
  EQS(common_prefix("", "a"), "");
  EQS(common_suffix("", "a"), "");
  EQS(common_prefix("same", "same"), "same");
  EQS(common_suffix("same", "same"), "same");
  EQS(common_prefix("héllo", "hélp"), "hél");
  EQS(common_suffix("héllo", "hélp"), "");
  EQS(common_prefix("running", "jumping"), "");
  EQS(common_suffix("running", "jumping"), "ing");
  EQS(common_prefix("test.csv", "data.csv"), "");
  EQS(common_suffix("test.csv", "data.csv"), ".csv");
  EQS(common_prefix("abc", "abcdef"), "abc");
  EQS(common_suffix("abc", "abcdef"), "");
  EQV(ngrams("hello", 2), (VS{"he", "el", "ll", "lo"}));
  EQV(ngrams("hello", 3), (VS{"hel", "ell", "llo"}));
  EQV(ngrams("hello", 5), (VS{"hello"}));
  EQV(ngrams("hello", 6), (VS{}));
  EQV(ngrams("hello", 1), (VS{"h", "e", "l", "l", "o"}));
  EQV(ngrams("hello", 0), (VS{}));
  EQV(ngrams("héllo", 2), (VS{"hé", "él", "ll", "lo"}));
  EQV(ngrams("", 2), (VS{}));
  EQV(ngrams("日本語", 2), (VS{"日本", "本語"}));
  EQV(word_ngrams("the quick brown fox", 2), (VS{"the quick", "quick brown", "brown fox"}));
  EQV(word_ngrams("the quick brown fox", 1), (VS{"the", "quick", "brown", "fox"}));
  EQV(word_ngrams("the quick brown fox", 4), (VS{"the quick brown fox"}));
  EQV(word_ngrams("the quick", 3), (VS{}));
  EQV(word_ngrams("  a  b ", 2), (VS{"a b"}));
  EQV(word_ngrams("", 1), (VS{}));
  EQV(word_ngrams("a b c", 0), (VS{}));
}
TEST(phonetics_and_fuzzy) {
  EQS(soundex("Robert"), "R163");
  EQS(soundex("Rupert"), "R163");
  EQS(soundex("Rubin"), "R150");
  EQS(soundex("Ashcraft"), "A261");
  EQS(soundex("Ashcroft"), "A261");
  EQS(soundex("Tymczak"), "T522");
  EQS(soundex("Pfister"), "P236");
  EQS(soundex("Honeyman"), "H555");
  EQS(soundex("Lee"), "L000");
  EQS(soundex(""), "");
  EQS(soundex("123"), "");
  EQS(soundex("Jackson"), "J250");
  EQS(soundex("Washington"), "W252");
  EQS(soundex("Lloyd"), "L300");
  EQS(soundex("Gutierrez"), "G362");
  EQS(soundex("Euler"), "E460");
  EQS(soundex("Ellery"), "E460");
  EQS(soundex("Gauss"), "G200");
  EQS(soundex("Hilbert"), "H416");
  EQS(soundex("Knuth"), "K530");
  EQS(soundex("Lukasiewicz"), "L222");
  EQS(soundex("Ghosh"), "G200");
  EQS(soundex("O'Hara"), "O600");
  EQS(soundex("smith"), "S530");
  EQS(soundex("Smyth"), "S530");
  EQS(soundex("Müller"), "M460");
  EQS(soundex("a"), "A000");
  EQS(soundex("Zhang"), "Z520");
  EQS(soundex("Bartholomew"), "B634");
  EQS(metaphone_lite("Smith"), "SM0");
  EQS(metaphone_lite("Phone"), "FN");
  EQS(metaphone_lite("Wright"), "RT");
  EQS(metaphone_lite("Knight"), "NT");
  EQS(metaphone_lite("Xavier"), "SFR");
  EQS(metaphone_lite("Thomas"), "0MS");
  EQS(metaphone_lite("Schmidt"), "SKMTT");
  EQS(metaphone_lite("Michael"), "MXL");
  EQS(metaphone_lite("Judge"), "JJ");
  EQS(metaphone_lite("Aeon"), "EN");
  EQS(metaphone_lite("Bomb"), "BM");
  EQS(metaphone_lite("Science"), "SNS");
  EQS(metaphone_lite("Quick"), "KK");
  EQS(metaphone_lite("Cheese"), "XS");
  EQS(metaphone_lite("Hello"), "HL");
  EQS(metaphone_lite("Wheel"), "WL");
  EQS(metaphone_lite(""), "");
  EQS(metaphone_lite("123"), "");
  EQS(metaphone_lite("Gnome"), "NM");
  EQS(metaphone_lite("Pneumonia"), "NMN");
  EQS(metaphone_lite("Station"), "STXN");
  EQS(metaphone_lite("Dodge"), "TJ");
  CHECK((sounds_like("Robert", "Rupert")) == true);
  CHECK((sounds_like("Smith", "Smyth")) == true);
  CHECK((sounds_like("abc", "xyz")) == false);
  CHECK((sounds_like("", "")) == false);
  CHECK((sounds_like("Tymczak", "Tymczuk")) == true);
  CHECK((sounds_like("Lee", "Li")) == true);
  EQS(closest_match("aple", (VS{"apple", "maple", "pear"})), "apple");
  EQS(closest_match("PEAR", (VS{"apple", "maple", "pear"})), "pear");
  EQS(closest_match("mapel", (VS{"apple", "maple", "pear"})), "maple");
  EQS(closest_match("x", (VS{})), "");
  EQI(closest_index("aple", (VS{"apple", "maple", "pear"})), 0);
  EQI(closest_index("pea", (VS{"apple", "maple", "pear"})), 2);
  EQI(closest_index("x", (VS{})), -1);
  EQS(closest_match("", (VS{"apple", "maple", "pear"})), "apple");
  CHECK((is_similar("hello", "hallo", 0.75)) == true);
  CHECK((is_similar("hello", "hallo", 0.85)) == false);
  CHECK((is_similar("kitten", "sitting")) == false);
  CHECK((is_similar("kitten", "sitting", 0.5)) == true);
  CHECK((is_similar("same", "same")) == true);
  CHECK((is_similar("", "")) == true);
}
TEST(encodings) {
  EQS(base64_encode(std::string_view("", 0)), "");
  EQS(base64url_encode(std::string_view("", 0)), "");
  CHECK(base64_decode("") == std::string("", 0));
  CHECK(base64url_decode("") == std::string("", 0));
  EQS(hex_encode(std::string_view("", 0)), "");
  CHECK(hex_decode("") == std::string("", 0));
  EQS(base64_encode(std::string_view("f", 1)), "Zg==");
  EQS(base64url_encode(std::string_view("f", 1)), "Zg");
  CHECK(base64_decode("Zg==") == std::string("f", 1));
  CHECK(base64url_decode("Zg") == std::string("f", 1));
  EQS(hex_encode(std::string_view("f", 1)), "66");
  CHECK(hex_decode("66") == std::string("f", 1));
  EQS(base64_encode(std::string_view("fo", 2)), "Zm8=");
  EQS(base64url_encode(std::string_view("fo", 2)), "Zm8");
  CHECK(base64_decode("Zm8=") == std::string("fo", 2));
  CHECK(base64url_decode("Zm8") == std::string("fo", 2));
  EQS(hex_encode(std::string_view("fo", 2)), "666f");
  CHECK(hex_decode("666F") == std::string("fo", 2));
  EQS(base64_encode(std::string_view("foo", 3)), "Zm9v");
  EQS(base64url_encode(std::string_view("foo", 3)), "Zm9v");
  CHECK(base64_decode("Zm9v") == std::string("foo", 3));
  CHECK(base64url_decode("Zm9v") == std::string("foo", 3));
  EQS(hex_encode(std::string_view("foo", 3)), "666f6f");
  CHECK(hex_decode("666F6F") == std::string("foo", 3));
  EQS(base64_encode(std::string_view("foob", 4)), "Zm9vYg==");
  EQS(base64url_encode(std::string_view("foob", 4)), "Zm9vYg");
  CHECK(base64_decode("Zm9vYg==") == std::string("foob", 4));
  CHECK(base64url_decode("Zm9vYg") == std::string("foob", 4));
  EQS(hex_encode(std::string_view("foob", 4)), "666f6f62");
  CHECK(hex_decode("666F6F62") == std::string("foob", 4));
  EQS(base64_encode(std::string_view("fooba", 5)), "Zm9vYmE=");
  EQS(base64url_encode(std::string_view("fooba", 5)), "Zm9vYmE");
  CHECK(base64_decode("Zm9vYmE=") == std::string("fooba", 5));
  CHECK(base64url_decode("Zm9vYmE") == std::string("fooba", 5));
  EQS(hex_encode(std::string_view("fooba", 5)), "666f6f6261");
  CHECK(hex_decode("666F6F6261") == std::string("fooba", 5));
  EQS(base64_encode(std::string_view("foobar", 6)), "Zm9vYmFy");
  EQS(base64url_encode(std::string_view("foobar", 6)), "Zm9vYmFy");
  CHECK(base64_decode("Zm9vYmFy") == std::string("foobar", 6));
  CHECK(base64url_decode("Zm9vYmFy") == std::string("foobar", 6));
  EQS(hex_encode(std::string_view("foobar", 6)), "666f6f626172");
  CHECK(hex_decode("666F6F626172") == std::string("foobar", 6));
  EQS(base64_encode(std::string_view("h\303\251llo w\303\266rld", 13)), "aMOpbGxvIHfDtnJsZA==");
  EQS(base64url_encode(std::string_view("h\303\251llo w\303\266rld", 13)), "aMOpbGxvIHfDtnJsZA");
  CHECK(base64_decode("aMOpbGxvIHfDtnJsZA==") == std::string("h\303\251llo w\303\266rld", 13));
  CHECK(base64url_decode("aMOpbGxvIHfDtnJsZA") == std::string("h\303\251llo w\303\266rld", 13));
  EQS(hex_encode(std::string_view("h\303\251llo w\303\266rld", 13)), "68c3a96c6c6f2077c3b6726c64");
  CHECK(hex_decode("68C3A96C6C6F2077C3B6726C64") == std::string("h\303\251llo w\303\266rld", 13));
  EQS(base64_encode(std::string_view("\377\376\375", 3)), "//79");
  EQS(base64url_encode(std::string_view("\377\376\375", 3)), "__79");
  CHECK(base64_decode("//79") == std::string("\377\376\375", 3));
  CHECK(base64url_decode("__79") == std::string("\377\376\375", 3));
  EQS(hex_encode(std::string_view("\377\376\375", 3)), "fffefd");
  CHECK(hex_decode("FFFEFD") == std::string("\377\376\375", 3));
  EQS(base64_encode(std::string_view("\373\377\277", 3)), "+/+/");
  EQS(base64url_encode(std::string_view("\373\377\277", 3)), "-_-_");
  CHECK(base64_decode("+/+/") == std::string("\373\377\277", 3));
  CHECK(base64url_decode("-_-_") == std::string("\373\377\277", 3));
  EQS(hex_encode(std::string_view("\373\377\277", 3)), "fbffbf");
  CHECK(hex_decode("FBFFBF") == std::string("\373\377\277", 3));
  EQS(base64_encode(std::string_view("any carnal pleas", 16)), "YW55IGNhcm5hbCBwbGVhcw==");
  EQS(base64url_encode(std::string_view("any carnal pleas", 16)), "YW55IGNhcm5hbCBwbGVhcw");
  CHECK(base64_decode("YW55IGNhcm5hbCBwbGVhcw==") == std::string("any carnal pleas", 16));
  CHECK(base64url_decode("YW55IGNhcm5hbCBwbGVhcw") == std::string("any carnal pleas", 16));
  EQS(hex_encode(std::string_view("any carnal pleas", 16)), "616e79206361726e616c20706c656173");
  CHECK(hex_decode("616E79206361726E616C20706C656173") == std::string("any carnal pleas", 16));
  EQS(base64_encode(std::string_view("\000\001\002", 3)), "AAEC");
  EQS(base64url_encode(std::string_view("\000\001\002", 3)), "AAEC");
  CHECK(base64_decode("AAEC") == std::string("\000\001\002", 3));
  CHECK(base64url_decode("AAEC") == std::string("\000\001\002", 3));
  EQS(hex_encode(std::string_view("\000\001\002", 3)), "000102");
  CHECK(hex_decode("000102") == std::string("\000\001\002", 3));
  EQS(base64_encode(std::string_view("~~~\077\077\077>>>", 9)), "fn5+Pz8/Pj4+");
  EQS(base64url_encode(std::string_view("~~~\077\077\077>>>", 9)), "fn5-Pz8_Pj4-");
  CHECK(base64_decode("fn5+Pz8/Pj4+") == std::string("~~~\077\077\077>>>", 9));
  CHECK(base64url_decode("fn5-Pz8_Pj4-") == std::string("~~~\077\077\077>>>", 9));
  EQS(hex_encode(std::string_view("~~~\077\077\077>>>", 9)), "7e7e7e3f3f3f3e3e3e");
  CHECK(hex_decode("7E7E7E3F3F3F3E3E3E") == std::string("~~~\077\077\077>>>", 9));
  EQS(base64_encode(std::string_view("\346\227\245\346\234\254\350\252\236", 9)), "5pel5pys6Kqe");
  EQS(base64url_encode(std::string_view("\346\227\245\346\234\254\350\252\236", 9)), "5pel5pys6Kqe");
  CHECK(base64_decode("5pel5pys6Kqe") == std::string("\346\227\245\346\234\254\350\252\236", 9));
  CHECK(base64url_decode("5pel5pys6Kqe") == std::string("\346\227\245\346\234\254\350\252\236", 9));
  EQS(hex_encode(std::string_view("\346\227\245\346\234\254\350\252\236", 9)), "e697a5e69cace8aa9e");
  CHECK(hex_decode("E697A5E69CACE8AA9E") == std::string("\346\227\245\346\234\254\350\252\236", 9));
  EQS(base64_decode("Zm9vYg"), "foob");
  EQS(base64_decode("Zm9v\nYg=="), "foob");
  EQS(base64_decode("Zm9v!"), "");
  EQS(base64_decode("Z"), "");
  EQS(base64_decode("Zg="), "");
  EQS(base64_decode("===="), "");
  EQS(base64_decode("Zm9vYg="), "");
  EQS(base64_decode("Zg=="), "f");
  EQS(base64_decode(""), "");
  CHECK(base64url_decode("-_-_") == std::string("\xfb\xff\xbf", 3));
  CHECK(base64_decode("+/+/") == std::string("\xfb\xff\xbf", 3));
  EQS(base64_decode("-_-_"), "");
  EQS(hex_decode("abc"), "");
  EQS(hex_decode("zz"), "");
  EQS(hex_decode("4a4B"), "JK");
  EQS(hex_decode(""), "");
  EQS(hex_encode(""), "");
  EQS(url_encode("a b&c=d/e?f"), "a%20b%26c%3Dd%2Fe%3Ff");
  EQS(url_decode("a%20b%26c%3Dd%2Fe%3Ff"), "a b&c=d/e?f");
  EQS(url_decode_form("a+b%26c%3Dd%2Fe%3Ff"), "a b&c=d/e?f");
  EQS(url_encode("héllo wörld"), "h%C3%A9llo%20w%C3%B6rld");
  EQS(url_decode("h%C3%A9llo%20w%C3%B6rld"), "héllo wörld");
  EQS(url_decode_form("h%C3%A9llo+w%C3%B6rld"), "héllo wörld");
  EQS(url_encode("100%"), "100%25");
  EQS(url_decode("100%25"), "100%");
  EQS(url_decode_form("100%25"), "100%");
  EQS(url_encode("~tilde-_."), "~tilde-_.");
  EQS(url_decode("~tilde-_."), "~tilde-_.");
  EQS(url_decode_form("~tilde-_."), "~tilde-_.");
  EQS(url_encode("日本"), "%E6%97%A5%E6%9C%AC");
  EQS(url_decode("%E6%97%A5%E6%9C%AC"), "日本");
  EQS(url_decode_form("%E6%97%A5%E6%9C%AC"), "日本");
  EQS(url_encode(""), "");
  EQS(url_decode(""), "");
  EQS(url_decode_form(""), "");
  EQS(url_encode("a+b"), "a%2Bb");
  EQS(url_decode("a%2Bb"), "a+b");
  EQS(url_decode_form("a%2Bb"), "a+b");
  EQS(url_encode("AZaz09"), "AZaz09");
  EQS(url_decode("AZaz09"), "AZaz09");
  EQS(url_decode_form("AZaz09"), "AZaz09");
  EQS(url_encode("tab\there"), "tab%09here");
  EQS(url_decode("tab%09here"), "tab\there");
  EQS(url_decode_form("tab%09here"), "tab\there");
  EQS(url_encode("!*'();:@&=+$,/?#[]"), "%21%2A%27%28%29%3B%3A%40%26%3D%2B%24%2C%2F%3F%23%5B%5D");
  EQS(url_decode("%21%2A%27%28%29%3B%3A%40%26%3D%2B%24%2C%2F%3F%23%5B%5D"), "!*'();:@&=+$,/?#[]");
  EQS(url_decode_form("%21%2A%27%28%29%3B%3A%40%26%3D%2B%24%2C%2F%3F%23%5B%5D"), "!*'();:@&=+$,/?#[]");
  EQS(url_decode("100%"), "100%");
  EQS(url_decode("%zz%4"), "%zz%4");
  EQS(url_decode("a+b"), "a+b");
  EQS(url_decode_form("a+b%2Bc"), "a b+c");
  EQS(url_decode("%41%42"), "AB");
  EQS(csv_line((VS{"a", "b", "c"})), "a,b,c");
  EQS(csv_line((VS{"a,b", "c"})), "\"a,b\",c");
  EQS(csv_line((VS{"say \"hi\"", "x"})), "\"say \"\"hi\"\"\",x");
  EQS(csv_line((VS{"", "y"})), ",y");
  EQS(csv_line((VS{"multi\nline", "z"})), "\"multi\nline\",z");
  EQS(csv_line((VS{"plain"})), "plain");
  EQS(csv_line((VS{})), "");
  EQS(csv_line((VS{"a", "a", "a"})), "a,a,a");
  EQS(csv_line((VS{"é", "日本"})), "é,日本");
  EQS(csv_field("plain"), "plain");
  EQS(csv_field("a,b"), "\"a,b\"");
  EQS(csv_field("q\"q"), "\"q\"\"q\"");
  EQS(csv_field("line\nbreak"), "\"line\nbreak\"");
  EQS(csv_field("cr\rx"), "\"cr\rx\"");
  EQS(csv_field("é"), "é");
  EQS(csv_field(""), "");
  EQS(csv_field(" lead"), "\" lead\"");
  EQS(csv_field("trail "), "\"trail \"");
  EQS(csv_field("in side"), "in side");
  EQV(csv_parse_line("a,b,c"), (VS{"a", "b", "c"}));
  EQV(csv_parse_line("\"a,b\",c"), (VS{"a,b", "c"}));
  EQV(csv_parse_line("\"he said \"\"hi\"\"\",x"), (VS{"he said \"hi\"", "x"}));
  EQV(csv_parse_line(",,"), (VS{"", "", ""}));
  EQV(csv_parse_line("a,\"\",b"), (VS{"a", "", "b"}));
  EQV(csv_parse_line(" a , b "), (VS{" a ", " b "}));
  EQV(csv_parse_line("\"é\",\"日本\",z"), (VS{"é", "日本", "z"}));
  EQV(csv_parse_line("x"), (VS{"x"}));
  EQV(csv_parse_line("\"a\"\"b\""), (VS{"a\"b"}));
  EQV(csv_parse_line("\"multi\nline\",2"), (VS{"multi\nline", "2"}));
  EQV(csv_parse_line(""), (VS{""}));
  EQV(csv_parse_line("\"unterminated,x"), (VS{"unterminated,x"}));
  EQV(csv_parse_line("a\"b,c"), (VS{"a\"b", "c"}));
  EQS(json_quote("plain"), "\"plain\"");
  EQS(json_quote("say \"hi\""), "\"say \\\"hi\\\"\"");
  EQS(json_quote("back\\slash"), "\"back\\\\slash\"");
  EQS(json_quote("tab\t\nnl\r"), "\"tab\\t\\nnl\\r\"");
  EQS(json_quote("\001\037 ctrl"), "\"\\u0001\\u001f ctrl\"");
  EQS(json_quote("é日本😀"), "\"é日本😀\"");
  EQS(json_quote(""), "\"\"");
  EQS(json_quote("/slash/"), "\"/slash/\"");
}
TEST(hashes) {
  { const std::string m = std::string("", 0);
    CHECK(crc32(m) == 0LL); CHECK(adler32(m) == 1LL); CHECK(fnv1a(m) == 2166136261LL); CHECK(fnv1a_64(m) == -3750763034362895579LL); CHECK(djb2(m) == 5381LL);
    EQS(sha256(m), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"); EQS(sha1(m), "da39a3ee5e6b4b0d3255bfef95601890afd80709"); }
  { const std::string m = std::string("a", 1);
    CHECK(crc32(m) == 3904355907LL); CHECK(adler32(m) == 6422626LL); CHECK(fnv1a(m) == 3826002220LL); CHECK(fnv1a_64(m) == -5808556873153909620LL); CHECK(djb2(m) == 177670LL);
    EQS(sha256(m), "ca978112ca1bbdcafac231b39a23dc4da786eff8147c4e72b9807785afee48bb"); EQS(sha1(m), "86f7e437faa5a7fce15d1ddcb9eaeaea377667b8"); }
  { const std::string m = std::string("abc", 3);
    CHECK(crc32(m) == 891568578LL); CHECK(adler32(m) == 38600999LL); CHECK(fnv1a(m) == 440920331LL); CHECK(fnv1a_64(m) == -1792535898324117685LL); CHECK(djb2(m) == 193485963LL);
    EQS(sha256(m), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"); EQS(sha1(m), "a9993e364706816aba3e25717850c26c9cd0d89d"); }
  { const std::string m = std::string("foobar", 6);
    CHECK(crc32(m) == 2666930069LL); CHECK(adler32(m) == 145425018LL); CHECK(fnv1a(m) == 3214735720LL); CHECK(fnv1a_64(m) == -8821353812377114648LL); CHECK(djb2(m) == 4259602622LL);
    EQS(sha256(m), "c3ab8ff13720e8ad9047dd39466b3c8974e592c2fa383d4a3960714caef0c4f2"); EQS(sha1(m), "8843d7f92416211de9ebb963ff4ce28125932878"); }
  { const std::string m = std::string("123456789", 9);
    CHECK(crc32(m) == 3421780262LL); CHECK(adler32(m) == 152961502LL); CHECK(fnv1a(m) == 3146166556LL); CHECK(fnv1a_64(m) == 492395637191921148LL); CHECK(djb2(m) == 902675330LL);
    EQS(sha256(m), "15e2b0d3c33891ebb0f1ef609ec419420c20e320ce94c65fbc8c3312448eb225"); EQS(sha1(m), "f7c3bc1d808e04732adf679965ccc34ca7ae3441"); }
  { const std::string m = std::string("Wikipedia", 9);
    CHECK(crc32(m) == 2913648686LL); CHECK(adler32(m) == 300286872LL); CHECK(fnv1a(m) == 2717113616LL); CHECK(fnv1a_64(m) == 4976694661442710640LL); CHECK(djb2(m) == 2567971580LL);
    EQS(sha256(m), "d38b38a2dd476e045c299e8ee5d6466834456d97bd592a71746b423a6a05f386"); EQS(sha1(m), "664add438097fbd4307f814de8e62a10f8905588"); }
  { const std::string m = std::string("h\303\251llo w\303\266rld \346\227\245\346\234\254\350\252\236", 23);
    CHECK(crc32(m) == 4018508842LL); CHECK(adler32(m) == 2428636430LL); CHECK(fnv1a(m) == 3390879910LL); CHECK(fnv1a_64(m) == 5926300798635731846LL); CHECK(djb2(m) == 1032450098LL);
    EQS(sha256(m), "a0a3f8b70ea8c54c8659eb695ca59ebe216bca22f585c64307566406e4f6e483"); EQS(sha1(m), "f58a4c821d4526b5f36df3754a3618d83267c700"); }
  { const std::string m = std::string("\000\001\002\003\004\005\006\007\010\011\012\013\014\015\016\017\020\021\022\023\024\025\026\027\030\031\032\033\034\035\036\037 !\"#$%&'()*+,-./0123456789:;<=>\077@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~\177\200\201\202\203\204\205\206\207\210\211\212\213\214\215\216\217\220\221\222\223\224\225\226\227\230\231\232\233\234\235\236\237\240\241\242\243\244\245\246\247\250\251\252\253\254\255\256\257\260\261\262\263\264\265\266\267\270\271\272\273\274\275\276\277\300\301\302\303\304\305\306\307\310\311\312\313\314\315\316\317\320\321\322\323\324\325\326\327\330\331\332\333\334\335\336\337\340\341\342\343\344\345\346\347\350\351\352\353\354\355\356\357\360\361\362\363\364\365\366\367\370\371\372\373\374\375\376\377", 256);
    CHECK(crc32(m) == 688229491LL); CHECK(adler32(m) == 2918612865LL); CHECK(fnv1a(m) == 2426689733LL); CHECK(fnv1a_64(m) == 4774620800949106213LL); CHECK(djb2(m) == 2589693061LL);
    EQS(sha256(m), "40aff2e9d2d8922e47afd4648e6967497158785fbd1da870e7110266bf944880"); EQS(sha1(m), "4916d6bdb7f78e6803698cab32d1586ea457dfc8"); }
  { const std::string m = std::string("The quick brown fox jumps over the lazy dog", 43);
    CHECK(crc32(m) == 1095738169LL); CHECK(adler32(m) == 1541148634LL); CHECK(fnv1a(m) == 76545936LL); CHECK(fnv1a_64(m) == -866459186506731248LL); CHECK(djb2(m) == 885799134LL);
    EQS(sha256(m), "d7a8fbb307d7809469ca9abcb0082e4f8d5651e46d3cdb762d02d0bf37c9e592"); EQS(sha1(m), "2fd4e1c67a2d28fced849ee1bb76e7391b93eb12"); }
  { const std::string m = std::string("\000", 1);
    CHECK(crc32(m) == 3523407757LL); CHECK(adler32(m) == 65537LL); CHECK(fnv1a(m) == 84696351LL); CHECK(fnv1a_64(m) == -5808590958014384161LL); CHECK(djb2(m) == 177573LL);
    EQS(sha256(m), "6e340b9cffb37a989ca544e6bb780a2c78901d3fb33738768511a30617afa01d"); EQS(sha1(m), "5ba93c9db0cff93f52b521d7420e43f6eda2784f"); }
  { const std::string m = std::string(1000, 'a');
    CHECK(crc32(m) == 2587417091LL); CHECK(adler32(m) == 4191714040LL); CHECK(fnv1a(m) == 500786573LL); CHECK(fnv1a_64(m) == 4360425977657714541LL); CHECK(djb2(m) == 3510421101LL);
    EQS(sha256(m), "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3"); EQS(sha1(m), "291e9a6c66994949b57ba5e650361e98fc36b1ba"); }
  EQS(sha256("abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  EQS(sha256(""), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  EQS(sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"), "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
  EQS(sha1("abc"), "a9993e364706816aba3e25717850c26c9cd0d89d");
  EQS(sha256(std::string(1000000, 'a')), "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
  CHECK(crc32("123456789") == 0xCBF43926LL); CHECK(adler32("Wikipedia") == 0x11E60398LL); CHECK(fnv1a("a") == 0xE40C292CLL); CHECK(fnv1a("foobar") == 0xBF9CF968LL);
  CHECK(fnv1a_64("a") == (std::int64_t)0xAF63DC4C8601EC8CULL); CHECK(fnv1a_64("foobar") == (std::int64_t)0x85944171F73967E8ULL);
  EQS(caesar("Hello, World!", 3LL), "Khoor, Zruog!");
  EQS(caesar("Hello, World!", -3LL), "Ebiil, Tloia!");
  EQS(caesar("xyz XYZ", 3LL), "abc ABC");
  EQS(caesar("abc", 26LL), "abc");
  EQS(caesar("abc", 0LL), "abc");
  EQS(caesar("abc", 29LL), "def");
  EQS(caesar("é1!", 5LL), "é1!");
  EQS(caesar("", 4LL), "");
  EQS(caesar("abc", -29LL), "xyz");
  EQS(caesar("Zebra", 100000000000LL), "Difve");
  EQS(rot13("Hello, World!"), "Uryyb, Jbeyq!");
  EQS(atbash("Hello, World!"), "Svool, Dliow!");
  EQS(rot13("abc xyz"), "nop klm");
  EQS(atbash("abc xyz"), "zyx cba");
  EQS(rot13(""), "");
  EQS(atbash(""), "");
  EQS(rot13("é"), "é");
  EQS(atbash("é"), "é");
  { auto v = text_to_bytes("A\xc3\xa9"); CHECK(v.size() == 3 && v[0] == 65 && v[1] == 195 && v[2] == 169); }
  CHECK(bytes_to_text(std::vector<std::int64_t>{104, 105}) == "hi"); CHECK(bytes_to_text(std::vector<std::int64_t>{104, 256}).empty()); CHECK(bytes_to_text(std::vector<std::int64_t>{-1}).empty()); CHECK(bytes_to_text(std::vector<std::int64_t>{}).empty());
  CHECK((luhn_valid("79927398713")) == true);
  CHECK((luhn_valid("79927398710")) == false);
  CHECK((luhn_valid("4539 1488 0343 6467")) == true);
  CHECK((luhn_valid("4539-1488-0343-6467")) == true);
  CHECK((luhn_valid("1234")) == false);
  CHECK((luhn_valid("0")) == false);
  CHECK((luhn_valid("")) == false);
  CHECK((luhn_valid("ab")) == false);
  CHECK((luhn_valid("00")) == true);
  CHECK((luhn_valid("4111111111111111")) == true);
  CHECK((luhn_valid("4111111111111112")) == false);
  CHECK((luhn_valid("49927398716")) == true);
  CHECK((luhn_valid("1 2-3")) == false);
}
