#include "Json.h"
#include <charconv>
#include <locale>
#include <sstream>
#include <cmath>

namespace fugue {

// Shortest text that reads back as the same number, whatever the locale of the host.
#if defined(__APPLE__)      // the standard library there has this for doubles only since macOS 13.3
static bool doubleFrom(const char* b, const char* end, double& d) {
    std::istringstream in(std::string(b, end));
    in.imbue(std::locale::classic());
    return (in >> d) && in.peek() == std::istringstream::traits_type::eof();
}
static std::string doubleText(double v) {
    for (int digits = 1;; ++digits) {
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out.precision(digits);
        out << v;
        double back = 0;
        const auto s = out.str();
        if (digits == 17 || (doubleFrom(s.data(), s.data() + s.size(), back) && back == v)) return s;
    }
}
#else
static bool doubleFrom(const char* b, const char* end, double& d) {
    auto r = std::from_chars(b, end, d);
    return r.ec == std::errc() && r.ptr == end;
}
static std::string doubleText(double v) {
    char buf[40];
    return {buf, std::to_chars(buf, buf + sizeof buf, v).ptr};
}
#endif

void Json::set(const std::string& key, Json v) {
    for (auto& kv : obj_)
        if (kv.first == key) { kv.second = std::move(v); return; }
    obj_.emplace_back(key, std::move(v));
}

const Json* Json::find(const std::string& key) const {
    if (type_ != Type::Object) return nullptr;
    for (auto& kv : obj_)
        if (kv.first == key) return &kv.second;
    return nullptr;
}

static JsonError typeError(const std::string& what, const char* expected) {
    return JsonError("Поле «" + what + "»: ожидается " + expected);
}

int64_t Json::asInt(const std::string& what) const {
    if (type_ == Type::Int) return int_;
    if (type_ == Type::Double && std::floor(dbl_) == dbl_ && std::fabs(dbl_) < 1e15) return (int64_t) dbl_;
    throw typeError(what, "целое число");
}
double Json::asDouble(const std::string& what) const {
    if (type_ == Type::Int) return (double) int_;
    if (type_ == Type::Double) return dbl_;
    throw typeError(what, "число");
}
bool Json::asBool(const std::string& what) const {
    if (type_ != Type::Bool) throw typeError(what, "true или false");
    return int_ != 0;
}
const std::string& Json::asString(const std::string& what) const {
    if (type_ != Type::String) throw typeError(what, "строка");
    return str_;
}
const std::vector<Json>& Json::asArray(const std::string& what) const {
    if (type_ != Type::Array) throw typeError(what, "массив");
    return arr_;
}
void Json::requireObject(const std::string& what) const {
    if (type_ != Type::Object) throw typeError(what, "объект");
}

static void writeString(std::string& out, const std::string& s) {
    static const char* hex = "0123456789abcdef";
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) { out += "\\u00"; out += hex[c >> 4]; out += hex[c & 15]; }
                else out += (char) c;
        }
    }
    out += '"';
}

void Json::write(std::string& out, int indent, bool pretty) const {
    auto newline = [&](int n) { if (pretty) { out += '\n'; out.append((size_t) n * 2, ' '); } };
    switch (type_) {
        case Type::Null: out += "null"; break;
        case Type::Bool: out += int_ ? "true" : "false"; break;
        case Type::Int: out += std::to_string(int_); break;
        case Type::Double: {
            if (!std::isfinite(dbl_)) { out += "null"; break; }
            std::string s = doubleText(dbl_);
            if (s.find_first_of(".e") == std::string::npos) s += ".0";
            out += s;
            break;
        }
        case Type::String: writeString(out, str_); break;
        case Type::Array: {
            out += '[';
            for (size_t i = 0; i < arr_.size(); ++i) {
                if (i) out += ',';
                // Leaf-only containers stay on a single line to keep note lists readable.
                newline(indent + 1);
                arr_[i].write(out, indent + 1, pretty);
            }
            if (!arr_.empty()) newline(indent);
            out += ']';
            break;
        }
        case Type::Object: {
            bool flat = true;
            for (auto& kv : obj_) flat = flat && kv.second.type_ != Type::Array && kv.second.type_ != Type::Object;
            out += '{';
            for (size_t i = 0; i < obj_.size(); ++i) {
                if (i) out += flat && pretty ? ", " : ",";
                if (!flat) newline(indent + 1);
                writeString(out, obj_[i].first);
                out += pretty ? ": " : ":";
                obj_[i].second.write(out, indent + 1, pretty);
            }
            if (!flat) newline(indent);
            out += '}';
            break;
        }
    }
}

std::string Json::dump(bool pretty) const { std::string s; write(s, 0, pretty); return s; }

namespace {
struct Parser {
    const std::string& t;
    size_t p = 0;

    [[noreturn]] void fail(const std::string& msg) const {
        size_t line = 1, col = 1;
        for (size_t i = 0; i < p && i < t.size(); ++i) { if (t[i] == '\n') { ++line; col = 1; } else ++col; }
        throw JsonError("Ошибка JSON (строка " + std::to_string(line) + ", позиция " + std::to_string(col) + "): " + msg);
    }
    void ws() { while (p < t.size() && (t[p] == ' ' || t[p] == '\n' || t[p] == '\r' || t[p] == '\t')) ++p; }
    bool eat(char c) { ws(); if (p < t.size() && t[p] == c) { ++p; return true; } return false; }
    void expect(char c) { if (!eat(c)) fail(std::string("ожидается «") + c + "»"); }

    unsigned hex4() {
        if (p + 4 > t.size()) fail("неполная последовательность \\u");
        unsigned v = 0;
        for (int i = 0; i < 4; ++i) {
            char c = t[p++];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= unsigned(c - '0');
            else if (c >= 'a' && c <= 'f') v |= unsigned(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= unsigned(c - 'A' + 10);
            else fail("неверная последовательность \\u");
        }
        return v;
    }
    static void utf8(std::string& o, unsigned c) {
        if (c < 0x80) o += (char) c;
        else if (c < 0x800) { o += (char) (0xC0 | c >> 6); o += (char) (0x80 | (c & 63)); }
        else if (c < 0x10000) { o += (char) (0xE0 | c >> 12); o += (char) (0x80 | (c >> 6 & 63)); o += (char) (0x80 | (c & 63)); }
        else { o += (char) (0xF0 | c >> 18); o += (char) (0x80 | (c >> 12 & 63)); o += (char) (0x80 | (c >> 6 & 63)); o += (char) (0x80 | (c & 63)); }
    }
    std::string string() {
        expect('"');
        std::string o;
        for (;;) {
            if (p >= t.size()) fail("незакрытая строка");
            char c = t[p++];
            if (c == '"') return o;
            if (c != '\\') { o += c; continue; }
            if (p >= t.size()) fail("незакрытая строка");
            c = t[p++];
            switch (c) {
                case 'n': o += '\n'; break; case 't': o += '\t'; break; case 'r': o += '\r'; break;
                case 'b': o += '\b'; break; case 'f': o += '\f'; break;
                case '"': case '\\': case '/': o += c; break;
                case 'u': {
                    unsigned u = hex4();
                    if (u >= 0xD800 && u < 0xDC00) {
                        if (t.compare(p, 2, "\\u") != 0) fail("неполная суррогатная пара");
                        p += 2;
                        unsigned lo = hex4();
                        if (lo < 0xDC00 || lo > 0xDFFF) fail("неверная суррогатная пара");
                        u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00);
                    }
                    utf8(o, u);
                    break;
                }
                default: fail("неизвестное экранирование");
            }
        }
    }
    Json value(int depth) {
        if (depth > 64) fail("слишком глубокая вложенность");
        ws();
        if (p >= t.size()) fail("неожиданный конец файла");
        char c = t[p];
        if (c == '{') {
            ++p;
            Json o = Json::object();
            if (eat('}')) return o;
            do { ws(); auto k = string(); expect(':'); o.set(k, value(depth + 1)); } while (eat(','));
            expect('}');
            return o;
        }
        if (c == '[') {
            ++p;
            Json a = Json::array();
            if (eat(']')) return a;
            do a.push(value(depth + 1)); while (eat(','));
            expect(']');
            return a;
        }
        if (c == '"') return Json(string());
        if (t.compare(p, 4, "true") == 0) { p += 4; return Json(true); }
        if (t.compare(p, 5, "false") == 0) { p += 5; return Json(false); }
        if (t.compare(p, 4, "null") == 0) { p += 4; return Json(); }
        size_t e = p;
        while (e < t.size() && std::string("+-0123456789.eE").find(t[e]) != std::string::npos) ++e;
        if (e == p) fail("неожиданный символ");
        const char* b = t.data() + p; const char* end = t.data() + e;
        int64_t i;
        auto ri = std::from_chars(b, end, i);
        if (ri.ec == std::errc() && ri.ptr == end) { p = e; return Json(i); }
        double d;
        if (!doubleFrom(b, end, d)) fail("неверное число");
        p = e;
        return Json(d);
    }
};
} // namespace

Json Json::parse(const std::string& text) {
    Parser ps{text};
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) ps.p = 3;
    Json v = ps.value(0);
    ps.ws();
    if (ps.p != text.size()) ps.fail("лишние данные после конца документа");
    return v;
}

} // namespace fugue
