#ifdef OPENDDS_HAS_CXX11

#include <dds/rtpsrelaylib/Name.h>

#include <gtest/gtest.h>

#include <sstream>

using namespace RtpsRelay;

namespace {
  Atom make_class(const char* characters, bool negated = false)
  {
    Atom atom(Atom::CHARACTER_CLASS);
    for (const char* p = characters; *p; ++p) {
      atom.add_to_class(static_cast<unsigned char>(*p));
    }
    if (negated) {
      atom.negate_class();
    }
    return atom;
  }

  std::string stringify(const Atom& atom)
  {
    std::stringstream ss;
    ss << atom;
    return ss.str();
  }

  std::string stringify(const Name& name)
  {
    std::stringstream ss;
    ss << name;
    return ss.str();
  }

  void test_parse(const std::string& s, const Name& expected, bool pattern)
  {
    const Name actual(s);
    EXPECT_EQ(actual, expected) << s;
    EXPECT_EQ(actual.is_pattern(), pattern) << s;
    EXPECT_NE(actual.is_literal(), pattern) << s;
  }

  Name literal(const std::string& s)
  {
    Name name;
    for (const char c : s) {
      name.push_back(Atom(c));
    }
    return name;
  }
}

TEST(tools_dds_rtpsrelaylib_Name, Atom_kinds)
{
  EXPECT_EQ(Atom('z').kind(), Atom::CHARACTER);
  EXPECT_EQ(Atom('z').character(), 'z');
  EXPECT_FALSE(Atom('z').is_pattern());
  EXPECT_TRUE(make_class("abc").is_pattern());
  EXPECT_TRUE(Atom(Atom::ANY_CHARACTER).is_pattern());
  EXPECT_TRUE(Atom(Atom::ANY_SEQUENCE).is_pattern());
}

TEST(tools_dds_rtpsrelaylib_Name, Atom_matches)
{
  EXPECT_TRUE(Atom('a').matches('a'));
  EXPECT_FALSE(Atom('a').matches('b'));
  EXPECT_TRUE(make_class("abc").matches('b'));
  EXPECT_FALSE(make_class("abc").matches('d'));
  EXPECT_FALSE(make_class("abc", true).matches('b'));
  EXPECT_TRUE(make_class("abc", true).matches('\xff'));
  EXPECT_TRUE(Atom(Atom::ANY_CHARACTER).matches('x'));
}

TEST(tools_dds_rtpsrelaylib_Name, Atom_equal)
{
  EXPECT_EQ(Atom('z'), Atom('z'));
  EXPECT_EQ(make_class("abc"), make_class("cba"));
  EXPECT_EQ(make_class("abc", true), make_class("abc", true));
  EXPECT_EQ(Atom(Atom::ANY_CHARACTER), Atom(Atom::ANY_CHARACTER));
  EXPECT_EQ(Atom(Atom::ANY_SEQUENCE), Atom(Atom::ANY_SEQUENCE));

  EXPECT_NE(Atom('z'), make_class("z"));
  EXPECT_NE(make_class("abc"), make_class("abc", true));
  EXPECT_NE(make_class("abc"), make_class("ab"));
  EXPECT_NE(Atom(Atom::ANY_CHARACTER), Atom(Atom::ANY_SEQUENCE));
  EXPECT_NE(Atom(Atom::ANY_SEQUENCE), Atom('z'));
}

TEST(tools_dds_rtpsrelaylib_Name, AtomHash)
{
  EXPECT_EQ(AtomHash()(make_class("abc")), AtomHash()(make_class("cba")));
  EXPECT_NE(AtomHash()(make_class("abc")), AtomHash()(make_class("abc", true)));
  EXPECT_NE(AtomHash()(Atom('a')), AtomHash()(Atom('b')));
}

TEST(tools_dds_rtpsrelaylib_Name, Atom_stringify)
{
  EXPECT_EQ(stringify(Atom('a')), "a");
  EXPECT_EQ(stringify(make_class("abc")), "[abc]");
  EXPECT_EQ(stringify(make_class("abc", true)), "[!abc]");
  EXPECT_EQ(stringify(make_class("]-^")), "[\\-\\]\\^]");
  EXPECT_EQ(stringify(Atom(Atom::ANY_CHARACTER)), "?");
  EXPECT_EQ(stringify(Atom(Atom::ANY_SEQUENCE)), "*");
  EXPECT_EQ(stringify(Atom('[')), "\\[");
  EXPECT_EQ(stringify(Atom(']')), "\\]");
  EXPECT_EQ(stringify(Atom('!')), "\\!");
  EXPECT_EQ(stringify(Atom('\\')), "\\\\");
  EXPECT_EQ(stringify(Atom('?')), "\\?");
  EXPECT_EQ(stringify(Atom('*')), "\\*");
}

TEST(tools_dds_rtpsrelaylib_Name, parse)
{
  test_parse("", Name(), false);
  test_parse("abc", literal("abc"), false);
  test_parse("]", literal("]"), false);

  // A name that isn't a pattern is used as is, like DCPS::PartitionName does
  test_parse("\\?", literal("\\?"), false);
  test_parse("\\\\", literal("\\\\"), false);
  test_parse("a\\", literal("a\\"), false);

  // Without a closing ']', '[' is a plain character
  test_parse("[", literal("["), false);
  test_parse("[!", literal("[!"), false);
  test_parse("[]", literal("[]"), false);
  test_parse("[a-", literal("[a-"), false);

  {
    Name expected;
    expected.push_back(Atom(Atom::ANY_CHARACTER));
    test_parse("?", expected, true);
  }
  {
    Name expected;
    expected.push_back(Atom(Atom::ANY_SEQUENCE));
    test_parse("**", expected, true);
  }
  {
    Name expected;
    expected.push_back(Atom(Atom::ANY_SEQUENCE));
    expected.push_back(Atom('*'));
    test_parse("*\\*", expected, true);
  }
  {
    Name expected;
    expected.push_back(Atom(Atom::ANY_SEQUENCE));
    expected.push_back(Atom('.'));
    expected.push_back(Atom(Atom::ANY_CHARACTER));
    test_parse("*.?", expected, true);
  }
  {
    Name expected;
    expected.push_back(make_class("abc"));
    test_parse("[abc]", expected, true);
    test_parse("[a-c]", expected, true);
    test_parse("[ca-b]", expected, true);
  }
  {
    Name expected;
    expected.push_back(make_class("0123456789"));
    test_parse("[[:digit:]]", expected, true);
  }
  {
    Name expected;
    expected.push_back(make_class("0123456789", true));
    test_parse("[!0-9]", expected, true);
    test_parse("[^0-9]", expected, true);
  }
  {
    Name expected;
    expected.push_back(make_class("a-"));
    test_parse("[a-]", expected, true);
  }
  {
    // A reversed range is empty
    Name expected;
    expected.push_back(make_class(""));
    test_parse("[b-a]", expected, true);
  }
}

TEST(tools_dds_rtpsrelaylib_Name, range_to_last_character)
{
  // These used to loop forever
  Name name(std::string("[a-\x7f]"));
  ASSERT_NE(name.begin(), name.end());
  EXPECT_TRUE(name.begin()->matches('\x7f'));
  EXPECT_FALSE(name.begin()->matches('-'));

  Name high(std::string("[\x80-\xff]"));
  ASSERT_NE(high.begin(), high.end());
  EXPECT_TRUE(high.begin()->matches('\xff'));
  EXPECT_FALSE(high.begin()->matches('a'));
}

TEST(tools_dds_rtpsrelaylib_Name, begin_end)
{
  {
    Name name;
    EXPECT_EQ(name.begin(), name.end());
  }

  {
    Name name("a");
    EXPECT_NE(name.begin(), name.end());
    EXPECT_EQ(*name.begin(), Atom('a'));
  }
}

TEST(tools_dds_rtpsrelaylib_Name, equal_not_equal)
{
  Name a("a");
  Name glob("*");
  Name bracket("[]");

  EXPECT_EQ(a, a);
  EXPECT_EQ(glob, glob);
  EXPECT_EQ(bracket, bracket);

  EXPECT_NE(a, glob);
  EXPECT_NE(glob, bracket);
  EXPECT_NE(bracket, a);
}

TEST(tools_dds_rtpsrelaylib_Name, Name_stringify)
{
  EXPECT_EQ(stringify(Name("a[bc][d-e][!fg][!h-i]*?")), "a[bc][de][!fg][!hi]*?");
}

#endif
