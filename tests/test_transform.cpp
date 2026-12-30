#include "Generator.h"
#include <catch2/catch_test_macros.hpp>
using namespace fugue;

static Notes theme() { return {{60, 0, 240, 90, false, 0}, {64, 240, 120, 90, false, 1}, {62, 480, 480, 90, false, 2}, {67, 960, 360, 90, false, 3}}; }
static TransformContext ctx(PitchMode m = PitchMode::Chromatic) { TransformContext c; c.mode = m; c.length = 1920; return c; }

TEST_CASE("Retrograde is an involution and mirrors time") {
    auto n = theme();
    auto r = retrograde(n, 1920);
    CHECK(retrograde(r, 1920) == n);
    REQUIRE(r.size() == n.size());
    for (size_t i = 0; i < n.size(); ++i) {
        CHECK(r[i].start == 1920 - n[n.size() - 1 - i].end());
        CHECK(r[i].pitch == n[n.size() - 1 - i].pitch);
    }
}
TEST_CASE("Inversion is an involution") {
    for (auto m : {PitchMode::Chromatic, PitchMode::Diatonic}) {
        auto c = ctx(m); c.axis = 62;
        CHECK(invert(invert(theme(), c), c) == theme());
    }
    auto i = invert(theme(), ctx());
    CHECK(i[1].pitch == 56);
}
TEST_CASE("RI applies I first, then R") {
    Transformation t{{{OpKind::I}, {OpKind::R}}};
    auto c = ctx();
    CHECK(apply(t, theme(), c) == retrograde(invert(theme(), ctx()), 1920));
    CHECK(formula(t) == "R∘I(S)");
}
TEST_CASE("Transpositions compose") {
    for (auto m : {PitchMode::Chromatic, PitchMode::Diatonic})
        CHECK(transpose(transpose(theme(), 3, ctx(m)), -7, ctx(m)) == transpose(theme(), -4, ctx(m)));
    auto d = transpose(theme(), 1, ctx(PitchMode::Diatonic));
    CHECK(d[0].pitch == 62); CHECK(d[1].pitch == 65);
}
TEST_CASE("Time scaling") {
    auto a = scaleTime(theme(), 2, 1, 120);
    CHECK(a[3].start == 1920); CHECK(a[3].dur == 720);
    CHECK(scaleTime(a, 1, 2, 120) == theme());
    auto d = scaleTime({{60, 0, 120}, {62, 120, 120}}, 1, 2, 120);
    CHECK(d[0].dur == 60); CHECK(d[1].start == 60);
    for (auto& n : scaleTime(theme(), 3, 2, 120)) { CHECK(n.start % 120 == 0); CHECK(n.dur >= 120); }
}
TEST_CASE("Contour mode keeps direction and stays in the scale") {
    auto c = ctx(PitchMode::Contour);
    auto i = invert(theme(), c), n = theme();
    for (size_t k = 0; k < i.size(); ++k) {
        CHECK(inScale(i[k].pitch, c.key));
        if (k) CHECK((i[k].pitch < i[k - 1].pitch) == (n[k].pitch > n[k - 1].pitch));
    }
}
TEST_CASE("Empty and single-note lines") {
    Transformation t{{{OpKind::I}, {OpKind::R}, {OpKind::T, 7}, {OpKind::Scale, 2, 1}}};
    auto c = ctx();
    CHECK(apply(t, {}, c).empty());
    c = ctx();
    auto one = apply(t, {{60, 0, 480}}, c);
    REQUIRE(one.size() == 1);
    CHECK(one[0].pitch == 67); CHECK(one[0].start == 2880); CHECK(one[0].dur == 960); CHECK(c.length == 3840);
}
TEST_CASE("Transformation text round trip") {
    Transformation t{{{OpKind::I}, {OpKind::T, -5}, {OpKind::Scale, 1, 2}}, PitchMode::Diatonic}, u;
    std::string e;
    REQUIRE(decode(encode(t), u, e));
    CHECK(t == u);
    CHECK_FALSE(decode("c:T999", u, e));
    CHECK_FALSE(decode("c:foo", u, e));
    CHECK_FALSE(e.empty());
}
TEST_CASE("Tonal and real answer") {
    Notes s{{60, 0, 480}, {67, 480, 480}, {64, 960, 480}, {62, 1440, 480}};
    auto r = realAnswer(s), t = tonalAnswer(s, Key{});
    CHECK(r[1].pitch == 74);
    CHECK(t[0].pitch == 67); CHECK(t[1].pitch == 72); CHECK(t[2].pitch == 71);
    Notes mod{{60, 0, 240}, {64, 240, 240}, {66, 480, 240}, {67, 720, 240}};      // ends in the dominant
    CHECK(tonalAnswer(mod, Key{}).back().pitch == 72);
}
