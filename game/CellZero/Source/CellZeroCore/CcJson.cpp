#include "CcJson.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace cc {

const Json& Json::At(const std::string& key) const {
    if (type != Type::Object) throw std::runtime_error("Json::At sobre un valor que no es objeto");
    auto it = obj.find(key);
    if (it == obj.end()) throw std::runtime_error("Json::At: falta la clave '" + key + "'");
    return it->second;
}

namespace {

struct Parser {
    const std::string& s;
    size_t i = 0;
    int depth = 0;

    explicit Parser(const std::string& in) : s(in) {}

    [[noreturn]] void Fail(const std::string& msg) const {
        throw std::runtime_error("JSON: " + msg + " en posicion " + std::to_string(i));
    }
    void SkipWs() {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) ++i;
    }
    char Peek() {
        if (i >= s.size()) Fail("fin inesperado");
        return s[i];
    }
    void Expect(char c) {
        if (i >= s.size() || s[i] != c) Fail(std::string("se esperaba '") + c + "'");
        ++i;
    }

    static void AppendUtf8(std::string& out, unsigned cp) {
        if (cp <= 0x7F) out.push_back(static_cast<char>(cp));
        else if (cp <= 0x7FF) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    unsigned ParseHex4() {
        if (i + 4 > s.size()) Fail("\\u incompleto");
        unsigned v = 0;
        for (int k = 0; k < 4; ++k) {
            char c = s[i++];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f') v |= static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= static_cast<unsigned>(c - 'A' + 10);
            else Fail("hex invalido en \\u");
        }
        return v;
    }

    std::string ParseString() {
        Expect('"');
        std::string out;
        while (true) {
            if (i >= s.size()) Fail("cadena sin cerrar");
            char c = s[i++];
            if (c == '"') break;
            if (c == '\\') {
                if (i >= s.size()) Fail("escape sin cerrar");
                char e = s[i++];
                switch (e) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        unsigned cp = ParseHex4();
                        if (cp >= 0xD800 && cp <= 0xDBFF && i + 6 <= s.size() && s[i] == '\\' && s[i + 1] == 'u') {
                            i += 2;
                            unsigned lo = ParseHex4();
                            if (lo >= 0xDC00 && lo <= 0xDFFF) cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        }
                        AppendUtf8(out, cp);
                        break;
                    }
                    default: Fail("escape desconocido");
                }
            } else {
                out.push_back(c);
            }
        }
        return out;
    }

    Json ParseValue() {
        if (++depth > 200) Fail("demasiada profundidad");
        SkipWs();
        Json v;
        char c = Peek();
        if (c == '"') {
            v.type = Json::Type::String;
            v.str = ParseString();
        } else if (c == '{') {
            v.type = Json::Type::Object;
            ++i;
            SkipWs();
            if (Peek() == '}') { ++i; }
            else {
                while (true) {
                    SkipWs();
                    std::string key = ParseString();
                    SkipWs();
                    Expect(':');
                    v.obj[key] = ParseValue();
                    SkipWs();
                    char n = Peek();
                    if (n == ',') { ++i; continue; }
                    Expect('}');
                    break;
                }
            }
        } else if (c == '[') {
            v.type = Json::Type::Array;
            ++i;
            SkipWs();
            if (Peek() == ']') { ++i; }
            else {
                while (true) {
                    v.arr.push_back(ParseValue());
                    SkipWs();
                    char n = Peek();
                    if (n == ',') { ++i; continue; }
                    Expect(']');
                    break;
                }
            }
        } else if (c == 't') {
            if (s.compare(i, 4, "true") != 0) Fail("literal invalido");
            v.type = Json::Type::Bool; v.b = true; i += 4;
        } else if (c == 'f') {
            if (s.compare(i, 5, "false") != 0) Fail("literal invalido");
            v.type = Json::Type::Bool; v.b = false; i += 5;
        } else if (c == 'n') {
            if (s.compare(i, 4, "null") != 0) Fail("literal invalido");
            v.type = Json::Type::Null; i += 4;
        } else if (c == '-' || (c >= '0' && c <= '9')) {
            size_t start = i;
            if (s[i] == '-') ++i;
            while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
            if (i < s.size() && s[i] == '.') { ++i; while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i; }
            if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
                ++i; if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
                while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
            }
            v.type = Json::Type::Number;
            v.num = std::strtod(s.substr(start, i - start).c_str(), nullptr);
        } else {
            Fail("caracter inesperado");
        }
        --depth;
        return v;
    }
};

} // namespace

Json ParseJson(const std::string& text) {
    Parser p(text);
    Json v = p.ParseValue();
    p.SkipWs();
    if (p.i != text.size()) p.Fail("contenido sobrante tras el JSON");
    return v;
}

std::string ReadTextFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("No se puede abrir " + path);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

namespace {

void AppendEscaped(const std::string& s, std::string& out) {
    out.push_back('"');
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    out.push_back('"');
}

void AppendIndent(std::string& out, int depth) {
    out.append(static_cast<size_t>(depth) * 2, ' ');
}

void DumpJson(const Json& j, std::string& out, bool pretty, int depth) {
    switch (j.type) {
        case Json::Type::Null:
            out += "null";
            break;
        case Json::Type::Bool:
            out += j.b ? "true" : "false";
            break;
        case Json::Type::Number: {
            const double v = j.num;
            if (!std::isfinite(v)) throw std::runtime_error("JsonToString: numero no finito");
            if (v == std::floor(v) && std::fabs(v) <= 9007199254740992.0) {
                char buf[32];
                std::snprintf(buf, sizeof(buf), "%lld", static_cast<long long>(v));
                out += buf;
            } else {
                char buf[48];
                std::snprintf(buf, sizeof(buf), "%.17g", v);
                out += buf;
            }
            break;
        }
        case Json::Type::String:
            AppendEscaped(j.str, out);
            break;
        case Json::Type::Array:
            out.push_back('[');
            if (!j.arr.empty()) {
                for (size_t i = 0; i < j.arr.size(); ++i) {
                    if (i) out.push_back(',');
                    if (pretty) {
                        out.push_back('\n');
                        AppendIndent(out, depth + 1);
                    }
                    DumpJson(j.arr[i], out, pretty, depth + 1);
                }
                if (pretty) {
                    out.push_back('\n');
                    AppendIndent(out, depth);
                }
            }
            out.push_back(']');
            break;
        case Json::Type::Object: {
            out.push_back('{');
            if (!j.obj.empty()) {
                bool first = true;
                for (const auto& kv : j.obj) {
                    if (!first) out.push_back(',');
                    first = false;
                    if (pretty) {
                        out.push_back('\n');
                        AppendIndent(out, depth + 1);
                    }
                    AppendEscaped(kv.first, out);
                    out.push_back(':');
                    if (pretty) out.push_back(' ');
                    DumpJson(kv.second, out, pretty, depth + 1);
                }
                if (pretty) {
                    out.push_back('\n');
                    AppendIndent(out, depth);
                }
            }
            out.push_back('}');
            break;
        }
        default:
            throw std::runtime_error("JsonToString: tipo no serializable");
    }
}

} // namespace

std::string JsonToString(const Json& j, bool pretty) {
    std::string out;
    DumpJson(j, out, pretty, 0);
    return out;
}

} // namespace cc
