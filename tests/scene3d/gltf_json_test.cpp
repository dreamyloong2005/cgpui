#include "../../src/scene_gltf/json_internal.hpp"

#include <iostream>
#include <limits>

namespace {
using namespace cgpui::scene3d::gltf;
using cgpui::Error;
using cgpui::ErrorCode;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool fails(auto action, ErrorCode expected = ErrorCode::invalid_argument) {
  try {
    action();
  } catch (const Error& error) {
    return error.code == expected && !error.message.empty();
  }
  return false;
}

bool rejects(std::string_view input, ErrorCode code = ErrorCode::invalid_argument) {
  return fails([&] { (void)parse_json(input); }, code);
}

bool access() {
  const auto doc = parse_json(" \r\t\n" R"({"asset":{"version":"2.0"},"x":[true,false,null,-2.50e+2]})" "  ");
  doc.keys({"asset", "x", "unused"});
  CHECK(doc.find("unused") == nullptr && doc.find("asset") == &doc.at("asset"));
  CHECK(doc.at("asset").at("version").text() == "2.0");
  const auto& items = doc.at("x").array();
  CHECK(items.size() == 4 && items[0].boolean() && !items[1].boolean());
  CHECK(std::holds_alternative<std::nullptr_t>(items[2].value));
  CHECK(items[3].number() == -250);
  CHECK(fails([&] { (void)doc.at("missing"); }));
  CHECK(fails([&] { doc.keys({"asset"}); }));
  CHECK(fails([&] { doc.at("x").keys({}); }));
  CHECK(fails([&] { (void)items[2].find("asset"); }));
  CHECK(fails([&] { (void)items[0].number(); }));
  CHECK(fails([&] { (void)items[1].index(); }));
  CHECK(fails([&] { (void)items[2].array(); }));
  CHECK(fails([&] { (void)items[3].boolean(); }));
  CHECK(fails([&] { (void)doc.text(); }));
  return true;
}

bool syntax() {
  for (auto input : {"", " ", "\vnull", "nul", "True", "fals", "true 1", "[]//", "/* */{}",
                     "{", "[", "[1", "[,]", "[1 2]", "[1,]", "{x:1}", R"({"x" 1})",
                     R"({"x":})", R"({"x":1,})", R"({"x":1,"x":2})", R"({"x":0,"\u0078":1})",
                     "-", "+1", "01", "-01", ".1", "1.", "1.e2", "-.1", "1e", "1e-", "1e++1",
                     "NaN", "Infinity", "-inf", "0x1", "1e400", "-1e-999"})
    CHECK(rejects(input));
  CHECK(rejects(std::string_view{"{}\0", 3}));
  CHECK(parse_json("0").index() == 0);
  CHECK(parse_json("4294967295").index() == std::numeric_limits<std::uint32_t>::max());
  CHECK(parse_json("42.0").index() == 42 && parse_json("2.3E1").index() == 23);
  CHECK(parse_json("4200.00e-2").index() == 42 && parse_json("0.0005e+4").index() == 5);
  CHECK(parse_json("99999999999999999e-17").unit_value() == 1.f);
  CHECK(parse_json("0.01e+2").unit_value() == 1.f && parse_json("-0").unit_value() == 0.f);
  CHECK(fails([] { (void)parse_json("10000000000000001e-16").unit_value(); }));
  CHECK(fails([] { (void)parse_json("-0.25").unit_value(); }));
  CHECK(parse_json("-0.01e+2").signed_unit_value() == -1);
  CHECK(parse_json("-99999999999999999e-17").signed_unit_value() == -1);
  CHECK(fails([] { (void)parse_json("-1.00000000000000001").signed_unit_value(); }));
  for (auto input : {"-1", "-0.1", "1e-5", "0.5", "4294967296", "1e308", R"("1")",
                     "4294967295.0000001", "0.99999999999999999", "10000000000000001e-16"})
    CHECK(fails([&] { (void)parse_json(input).index(); }));
  return true;
}

bool strings() {
  // Keep raw escapes out of CHECK's stringized diagnostic on MSVC.
  constexpr auto escaped = R"("\"\\\/\b\f\n\r\t")";
  constexpr auto nul = R"("a\u0000b")";
  constexpr auto unicode = R"("\u0080\u4E2D\ud83d\ude00\udbff\udfff")";
  CHECK(parse_json(escaped).text() == "\"\\/\b\f\n\r\t");
  CHECK(parse_json(nul).text() == std::string_view{"a\0b", 3});
  const std::string utf8 = "\xc2\x80\xe4\xb8\xad\xf0\x9f\x98\x80\xf4\x8f\xbf\xbf";
  CHECK(parse_json(unicode).text() == utf8);
  CHECK(parse_json("\"" + utf8 + "\"").text() == utf8);
  CHECK(rejects("{\"" + utf8 + "\":0," + unicode + ":1}"));
  for (auto input : {"\"", "\"\\", "\"\n\"", R"("\'")", R"("\a")", R"("\v")", R"("\x41")",
                     R"("\u")", R"("\u12")", R"("\u0x41")", R"("\u12-G")", R"("\ud800")",
                     R"("\udfff")", R"("\ud83d\ud83d")", R"("\ud83d\u0041")"})
    CHECK(rejects(input));
  for (const std::string bytes : {"\x80", "\xc0\x80", "\xc1\xbf", "\xc2", "\xc3\x20",
                                  "\xe0\x9f\x80", "\xed\xa0\x80", "\xed\xbf\xbf", "\xf0\x8f\xbf\xbf",
                                  "\xf0\x90\x80", "\xf4\x90\x80\x80", "\xf5\x80\x80\x80", "\xff"})
    CHECK(rejects("\"" + bytes + "\""));
  for (char c = 0; c < 32; ++c) CHECK(rejects(std::string{"\""} + c + "\""));
  return true;
}

bool budgets() {
  const auto full = std::string(32, '[') + "null" + std::string(32, ']');
  CHECK(parse_json(full).array().size() == 1);
  CHECK(rejects("{\"x\":" + full + "}", ErrorCode::asset_too_large));
  std::string values = "[0";
  for (unsigned i = 1; i < 65535; ++i) values += ",0";
  CHECK(parse_json(values + "]").array().size() == 65535);
  CHECK(rejects(values + ",0]", ErrorCode::asset_too_large));
  return true;
}

} // namespace

int main() {
  return access() && syntax() && strings() && budgets() ? 0 : 1;
}
