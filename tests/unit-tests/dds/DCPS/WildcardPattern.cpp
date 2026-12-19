#include <dds/DCPS/WildcardPattern.h>

#include <gtest/gtest.h>

#include <string>
#include <vector>

#ifdef __GLIBC__
#  include <fnmatch.h>
#endif

using namespace OpenDDS::DCPS;

namespace {
  bool fnmatch_like(const char* str, const char* pattern)
  {
    return WildcardPattern(pattern).matches(str);
  }

  bool like(const char* str, const char* pattern, bool char_classes = true)
  {
    return WildcardPattern(pattern, WildcardPattern::LIKE, char_classes).matches(str);
  }
}

TEST(dds_DCPS_WildcardPattern, wildcards)
{
  EXPECT_TRUE(fnmatch_like("", ""));
  EXPECT_FALSE(fnmatch_like("a", ""));
  EXPECT_TRUE(fnmatch_like("", "*"));
  EXPECT_TRUE(fnmatch_like("abc", "a?c"));
  EXPECT_FALSE(fnmatch_like("ac", "a?c"));
  EXPECT_TRUE(fnmatch_like("abc", "a*"));
  EXPECT_TRUE(fnmatch_like("abc", "*c"));
  EXPECT_TRUE(fnmatch_like("abc", "**b**"));
  EXPECT_FALSE(fnmatch_like("abc", "*d*"));
  // A '*' has to give back characters to what follows it
  EXPECT_TRUE(fnmatch_like("aab", "*ab"));
  EXPECT_TRUE(fnmatch_like("xaab", "*ab"));
  EXPECT_TRUE(fnmatch_like("!!", "*?"));
  EXPECT_TRUE(fnmatch_like("abcabd", "*abd"));
  EXPECT_TRUE(fnmatch_like("abab", "a*b*b"));
  EXPECT_FALSE(fnmatch_like("abab", "a*b*c"));
}

TEST(dds_DCPS_WildcardPattern, escapes)
{
  EXPECT_TRUE(fnmatch_like("*", "\\*"));
  EXPECT_FALSE(fnmatch_like("a", "\\*"));
  EXPECT_TRUE(fnmatch_like("?", "\\?"));
  EXPECT_TRUE(fnmatch_like("[a]", "\\[a]"));
  EXPECT_TRUE(fnmatch_like("\\", "\\\\"));
  EXPECT_TRUE(fnmatch_like("a", "\\a"));
  // A trailing '\' never matches
  EXPECT_FALSE(fnmatch_like("a", "a\\"));
  EXPECT_FALSE(fnmatch_like("a\\", "a\\"));
  EXPECT_FALSE(WildcardPattern("a\\").is_pattern());
  EXPECT_TRUE(WildcardPattern("*\\").is_pattern());
}

TEST(dds_DCPS_WildcardPattern, brackets)
{
  EXPECT_TRUE(fnmatch_like("b", "[abc]"));
  EXPECT_FALSE(fnmatch_like("d", "[abc]"));
  EXPECT_TRUE(fnmatch_like("d", "[!abc]"));
  EXPECT_TRUE(fnmatch_like("d", "[^abc]"));
  EXPECT_FALSE(fnmatch_like("a", "[^abc]"));
  EXPECT_TRUE(fnmatch_like("b", "[a-c]"));
  EXPECT_FALSE(fnmatch_like("d", "[a-c]"));
  EXPECT_TRUE(fnmatch_like("-", "[a-]"));
  EXPECT_TRUE(fnmatch_like("-", "[-a]"));
  EXPECT_TRUE(fnmatch_like("]", "[]]"));
  EXPECT_TRUE(fnmatch_like("x", "[!]]"));
  EXPECT_FALSE(fnmatch_like("]", "[!]]"));
  EXPECT_TRUE(fnmatch_like("^", "[]-a]"));
  // A reversed range is empty
  EXPECT_FALSE(fnmatch_like("a", "[c-a]"));
  EXPECT_FALSE(fnmatch_like("c", "[c-a]"));
  EXPECT_FALSE(fnmatch_like("-", "[c-a]"));
  // '\' escapes inside a bracket expression
  EXPECT_TRUE(fnmatch_like("]", "[\\]]"));
  EXPECT_FALSE(fnmatch_like("\\]", "[\\]]"));
  EXPECT_FALSE(fnmatch_like("b", "[a\\-c]"));
  EXPECT_TRUE(fnmatch_like("-", "[a\\-c]"));
  EXPECT_FALSE(fnmatch_like("b", "[a\\-]"));
}

TEST(dds_DCPS_WildcardPattern, unclosed_bracket)
{
  // Without a closing ']', '[' is a plain character
  EXPECT_FALSE(fnmatch_like("s", "[s"));
  EXPECT_TRUE(fnmatch_like("[s", "[s"));
  EXPECT_TRUE(fnmatch_like("[!", "[!"));
  EXPECT_TRUE(fnmatch_like("[]", "[]"));
  EXPECT_TRUE(fnmatch_like("[a-c", "[a-c"));
  EXPECT_TRUE(fnmatch_like("[secret", "[s*"));
  EXPECT_FALSE(fnmatch_like("secret", "[s*"));
  EXPECT_TRUE(fnmatch_like("b[", "[ab]["));
  EXPECT_TRUE(fnmatch_like("[", "[[]"));
  EXPECT_FALSE(WildcardPattern("[s").is_pattern());
}

TEST(dds_DCPS_WildcardPattern, bracket_elements)
{
  EXPECT_TRUE(fnmatch_like("5", "[[:digit:]]"));
  EXPECT_FALSE(fnmatch_like("x", "[[:digit:]]"));
  EXPECT_TRUE(fnmatch_like("x", "[![:digit:]]"));
  EXPECT_TRUE(fnmatch_like("x", "[[:digit:][:lower:]]"));
  EXPECT_TRUE(fnmatch_like("F", "[[:xdigit:]]"));
  EXPECT_FALSE(fnmatch_like("G", "[[:xdigit:]]"));
  EXPECT_TRUE(fnmatch_like(" ", "[[:space:]]"));
  EXPECT_TRUE(fnmatch_like("!", "[[:punct:]]"));
  EXPECT_FALSE(fnmatch_like("\xe9", "[[:alpha:]]"));
  // An unknown class never matches
  EXPECT_FALSE(fnmatch_like("a", "[[:bogus:]]"));
  EXPECT_FALSE(fnmatch_like("[[:bogus:]]", "[[:bogus:]]"));
  EXPECT_TRUE(WildcardPattern("[[:bogus:]]").is_pattern());
  // Collating symbols and equivalence classes are single characters
  EXPECT_TRUE(fnmatch_like("a", "[[.a.]]"));
  EXPECT_TRUE(fnmatch_like("-", "[[.-.]]"));
  EXPECT_TRUE(fnmatch_like("b", "[[.a.]-c]"));
  EXPECT_TRUE(fnmatch_like("a", "[[=a=]]"));
  EXPECT_FALSE(fnmatch_like("a", "[[.ab.]]"));
  // An equivalence class can't start a range, and a range ends at a '[' that
  // doesn't start a collating symbol
  EXPECT_TRUE(fnmatch_like("-", "[[=a=]-c]"));
  EXPECT_FALSE(fnmatch_like("b", "[[=a=]-c]"));
  EXPECT_TRUE(fnmatch_like(":]", "[a-[:digit:]]"));
  EXPECT_TRUE(fnmatch_like("c]", "[a-[=c=]]"));
  EXPECT_TRUE(fnmatch_like("b", "[a-[.c.]]"));
}

TEST(dds_DCPS_WildcardPattern, many_unclosed_brackets)
{
  // Each '[' is a plain character, found without scanning the rest of the
  // pattern again
  const std::string brackets(200000, '[');
  EXPECT_TRUE(fnmatch_like(brackets.c_str(), brackets.c_str()));
  EXPECT_FALSE(fnmatch_like(brackets.c_str(), (brackets + "\\]").c_str()));
  EXPECT_TRUE(fnmatch_like((brackets + "]").c_str(), (brackets + "\\]").c_str()));
}

TEST(dds_DCPS_WildcardPattern, high_characters)
{
  EXPECT_TRUE(fnmatch_like("\x7f", "[a-\x7f]"));
  EXPECT_FALSE(fnmatch_like("-", "[a-\x7f]"));
  EXPECT_TRUE(fnmatch_like("\xff", "[\x80-\xff]"));
  EXPECT_FALSE(fnmatch_like("a", "[\x80-\xff]"));
  EXPECT_TRUE(fnmatch_like("\xe9", "[!a]"));
  EXPECT_TRUE(fnmatch_like("\xe9", "?"));
}

TEST(dds_DCPS_WildcardPattern, many_stars)
{
  const std::string str(10000, 'a');
  EXPECT_FALSE(fnmatch_like(str.c_str(), "*a*a*a*a*a*a*a*a*a*a*b"));
  EXPECT_TRUE(fnmatch_like((str + "b").c_str(), "*a*a*a*a*a*a*a*a*a*a*b"));
}

TEST(dds_DCPS_WildcardPattern, like)
{
  EXPECT_TRUE(like("abc", "a_c"));
  EXPECT_TRUE(like("abc", "a%"));
  EXPECT_TRUE(like("aab", "%ab"));
  EXPECT_TRUE(like("!!", "%_"));
  EXPECT_TRUE(like("a*c", "a*c"));
  EXPECT_FALSE(like("abc", "a*c"));
  EXPECT_TRUE(like("a?c", "a?c"));
  EXPECT_FALSE(like("abc", "a?c"));
  // No escape character
  EXPECT_TRUE(like("a\\", "a\\"));
  EXPECT_TRUE(like("a\\b", "a\\_"));
  EXPECT_TRUE(like("\\", "[\\]"));
  // Bracket expressions are an extension that can be turned off
  EXPECT_TRUE(like("b", "[abc]"));
  EXPECT_TRUE(like("%", "[_%]"));
  EXPECT_FALSE(like("x", "[_%]"));
  EXPECT_TRUE(like("[s", "[s"));
  EXPECT_FALSE(like("b", "[abc]", false));
  EXPECT_TRUE(like("[abc]", "[abc]", false));
  EXPECT_TRUE(WildcardPattern("x[ab]%", WildcardPattern::LIKE).has_char_class());
  EXPECT_FALSE(WildcardPattern("x[ab", WildcardPattern::LIKE).has_char_class());
  EXPECT_FALSE(WildcardPattern("x[ab]", WildcardPattern::LIKE, false).has_char_class());
}

#ifdef __GLIBC__
namespace {
  void all_strings(const std::string& alphabet, size_t max_length, std::vector<std::string>& out)
  {
    out.push_back("");
    size_t start = 0;
    for (size_t length = 1; length <= max_length; ++length) {
      const size_t end = out.size();
      for (size_t i = start; i < end; ++i) {
        for (size_t j = 0; j < alphabet.size(); ++j) {
          out.push_back(out[i] + alphabet[j]);
        }
      }
      start = end;
    }
  }

  // Where glibc's result depends on the string being matched
  bool glibc_inconsistent(const std::string& pattern)
  {
    // An unclosed bracket expression ending in a range
    if (!pattern.empty() && pattern[pattern.size() - 1] == '-' && pattern.find('[') != std::string::npos) {
      return true;
    }
    // A "[=" that doesn't start an equivalence class
    for (size_t i = pattern.find("[="); i != std::string::npos; i = pattern.find("[=", i + 1)) {
      if (i + 4 >= pattern.size() || pattern[i + 3] != '=' || pattern[i + 4] != ']') {
        return true;
      }
    }
    return false;
  }

  void compare_with_glibc(const std::string& pattern_alphabet, size_t pattern_length,
                          const std::string& string_alphabet, size_t string_length)
  {
    std::vector<std::string> patterns, strings;
    all_strings(pattern_alphabet, pattern_length, patterns);
    all_strings(string_alphabet, string_length, strings);
    size_t failures = 0;
    for (size_t i = 0; i < patterns.size() && failures < 10; ++i) {
      if (glibc_inconsistent(patterns[i])) {
        continue;
      }
      const WildcardPattern pattern(patterns[i].c_str());
      for (size_t j = 0; j < strings.size(); ++j) {
        const bool expected = fnmatch(patterns[i].c_str(), strings[j].c_str(), 0) == 0;
        if (pattern.matches(strings[j].c_str()) != expected) {
          ADD_FAILURE() << "pattern \"" << patterns[i] << "\" string \"" << strings[j] << "\" fnmatch " << expected;
          ++failures;
        }
      }
    }
  }
}

TEST(dds_DCPS_WildcardPattern, glibc_fnmatch)
{
  compare_with_glibc("ab-!^][*?\\", 4, "ab-]![\\^", 3);
  compare_with_glibc("a-[]:.=!", 5, "a-[]:.=!", 2);

  static const char* const elements[] = {
    "[[:alnum:]]", "[[:alpha:]]", "[[:blank:]]", "[[:cntrl:]]", "[[:digit:]]", "[[:graph:]]",
    "[[:lower:]]", "[[:print:]]", "[[:punct:]]", "[[:space:]]", "[[:upper:]]", "[[:xdigit:]]",
    "[![:alpha:]]", "[[:bogus:]]", "[a-\x7f]", "[\x01-\xff]", "[\x80-\xff]", "[!\x80-\xff]",
    "[[.a.]-[.c.]]", "[[=a=]]", "[[.ab.]]", "[[=a=]-c]", "[a-[.c.]]", "[[:z:]]"
  };
  for (size_t i = 0; i < sizeof elements / sizeof elements[0]; ++i) {
    const WildcardPattern pattern(elements[i]);
    for (int c = 1; c < 256; ++c) {
      const char str[] = {static_cast<char>(c), 0};
      EXPECT_EQ(pattern.matches(str), fnmatch(elements[i], str, 0) == 0) << elements[i] << " " << c;
    }
  }
}
#endif
