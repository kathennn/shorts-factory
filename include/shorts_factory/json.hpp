#pragma once

#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace shorts_factory {

class Json {
public:
    using array_t = std::vector<Json>;
    using object_t = std::map<std::string, Json>;
    using value_t = std::variant<std::nullptr_t, bool, double, std::string, array_t, object_t>;

    Json() : value_(nullptr) {}
    Json(std::nullptr_t) : value_(nullptr) {}
    Json(bool v) : value_(v) {}
    Json(double v) : value_(v) {}
    Json(int v) : value_(static_cast<double>(v)) {}
    Json(std::string v) : value_(std::move(v)) {}
    Json(const char* v) : value_(std::string(v)) {}
    Json(array_t v) : value_(std::move(v)) {}
    Json(object_t v) : value_(std::move(v)) {}

    static Json object() { return object_t{}; }
    static Json array() { return array_t{}; }
    static Json parse(std::string_view input) {
        Parser parser(input);
        Json result = parser.parse_value();
        parser.skip_ws();
        if (!parser.done()) throw std::runtime_error("JSON contiene datos sobrantes.");
        return result;
    }

    bool is_null() const { return std::holds_alternative<std::nullptr_t>(value_); }
    bool is_bool() const { return std::holds_alternative<bool>(value_); }
    bool is_number() const { return std::holds_alternative<double>(value_); }
    bool is_string() const { return std::holds_alternative<std::string>(value_); }
    bool is_array() const { return std::holds_alternative<array_t>(value_); }
    bool is_object() const { return std::holds_alternative<object_t>(value_); }

    bool contains(const std::string& key) const {
        if (!is_object()) return false;
        return std::get<object_t>(value_).find(key) != std::get<object_t>(value_).end();
    }
    const Json* find(const std::string& key) const {
        if (!is_object()) return nullptr;
        const auto& o = std::get<object_t>(value_);
        const auto it = o.find(key);
        return it == o.end() ? nullptr : &it->second;
    }
    Json& operator[](const std::string& key) {
        if (is_null()) value_ = object_t{};
        if (!is_object()) throw std::runtime_error("JSON no es un objeto.");
        return std::get<object_t>(value_)[key];
    }
    const Json& at(const std::string& key) const {
        if (!is_object()) throw std::runtime_error("JSON no es un objeto.");
        return std::get<object_t>(value_).at(key);
    }
    array_t& as_array() {
        if (!is_array()) throw std::runtime_error("JSON no es una lista.");
        return std::get<array_t>(value_);
    }
    const array_t& as_array() const {
        if (!is_array()) throw std::runtime_error("JSON no es una lista.");
        return std::get<array_t>(value_);
    }
    std::string string_value(const std::string& fallback = {}) const {
        return is_string() ? std::get<std::string>(value_) : fallback;
    }
    double number_value(double fallback = 0.0) const {
        return is_number() ? std::get<double>(value_) : fallback;
    }
    bool bool_value(bool fallback = false) const {
        return is_bool() ? std::get<bool>(value_) : fallback;
    }
    std::string dump(int indent = 2) const {
        std::ostringstream out;
        dump_to(out, indent, 0);
        return out.str();
    }

private:
    value_t value_;

    class Parser {
    public:
        explicit Parser(std::string_view input) : input_(input) {}
        bool done() const { return pos_ >= input_.size(); }
        void skip_ws() { while (!done() && std::isspace(static_cast<unsigned char>(input_[pos_]))) ++pos_; }
        Json parse_value() {
            skip_ws();
            if (done()) fail("JSON vacío");
            const char c = input_[pos_];
            if (c == '{') return parse_object();
            if (c == '[') return parse_array();
            if (c == '"') return Json(parse_string());
            if (c == 't') { literal("true"); return Json(true); }
            if (c == 'f') { literal("false"); return Json(false); }
            if (c == 'n') { literal("null"); return Json(nullptr); }
            if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) return parse_number();
            fail("Token JSON no válido");
        }
    private:
        std::string_view input_;
        std::size_t pos_ = 0;
        [[noreturn]] void fail(const char* message) const {
            throw std::runtime_error(std::string(message) + " en posición " + std::to_string(pos_));
        }
        char take() { if (done()) fail("Fin inesperado"); return input_[pos_++]; }
        bool consume(char c) { if (!done() && input_[pos_] == c) { ++pos_; return true; } return false; }
        void expect(char c) { if (!consume(c)) fail("Carácter esperado"); }
        void literal(std::string_view value) {
            if (input_.substr(pos_, value.size()) != value) fail("Literal JSON no válido");
            pos_ += value.size();
        }
        static void append_utf8(std::string& out, std::uint32_t cp) {
            if (cp <= 0x7f) out.push_back(static_cast<char>(cp));
            else if (cp <= 0x7ff) {
                out.push_back(static_cast<char>(0xc0 | (cp >> 6)));
                out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
            } else if (cp <= 0xffff) {
                out.push_back(static_cast<char>(0xe0 | (cp >> 12)));
                out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3f)));
                out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
            } else {
                out.push_back(static_cast<char>(0xf0 | (cp >> 18)));
                out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3f)));
                out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3f)));
                out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
            }
        }
        std::uint32_t hex4() {
            std::uint32_t cp = 0;
            for (int i = 0; i < 4; ++i) {
                if (done()) fail("Escape Unicode incompleto");
                const char c = take();
                cp <<= 4;
                if (c >= '0' && c <= '9') cp |= static_cast<std::uint32_t>(c - '0');
                else if (c >= 'a' && c <= 'f') cp |= static_cast<std::uint32_t>(c - 'a' + 10);
                else if (c >= 'A' && c <= 'F') cp |= static_cast<std::uint32_t>(c - 'A' + 10);
                else fail("Escape Unicode no válido");
            }
            return cp;
        }
        std::string parse_string() {
            expect('"');
            std::string out;
            while (!done()) {
                const unsigned char c = static_cast<unsigned char>(take());
                if (c == '"') return out;
                if (c < 0x20) fail("Control no permitido en cadena");
                if (c != '\\') { out.push_back(static_cast<char>(c)); continue; }
                const char e = take();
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
                        std::uint32_t cp = hex4();
                        if (cp >= 0xd800 && cp <= 0xdbff) {
                            if (!consume('\\') || !consume('u')) fail("Par sustituto Unicode incompleto");
                            const std::uint32_t low = hex4();
                            if (low < 0xdc00 || low > 0xdfff) fail("Par sustituto Unicode no válido");
                            cp = 0x10000 + ((cp - 0xd800) << 10) + (low - 0xdc00);
                        }
                        append_utf8(out, cp);
                        break;
                    }
                    default: fail("Escape JSON no válido");
                }
            }
            fail("Cadena JSON sin cerrar");
        }
        Json parse_number() {
            const std::size_t start = pos_;
            consume('-');
            if (consume('0')) {
            } else {
                if (done() || !std::isdigit(static_cast<unsigned char>(input_[pos_]))) fail("Número no válido");
                while (!done() && std::isdigit(static_cast<unsigned char>(input_[pos_]))) ++pos_;
            }
            if (consume('.')) {
                if (done() || !std::isdigit(static_cast<unsigned char>(input_[pos_]))) fail("Fracción no válida");
                while (!done() && std::isdigit(static_cast<unsigned char>(input_[pos_]))) ++pos_;
            }
            if (consume('e') || consume('E')) {
                if (!consume('+')) consume('-');
                if (done() || !std::isdigit(static_cast<unsigned char>(input_[pos_]))) fail("Exponente no válido");
                while (!done() && std::isdigit(static_cast<unsigned char>(input_[pos_]))) ++pos_;
            }
            const std::string token(input_.substr(start, pos_ - start));
            char* end = nullptr;
            const double value = std::strtod(token.c_str(), &end);
            if (!end || *end || !std::isfinite(value)) fail("Número JSON fuera de rango");
            return Json(value);
        }
        Json parse_array() {
            expect('['); skip_ws();
            Json::array_t values;
            if (consume(']')) return Json(std::move(values));
            while (true) {
                values.push_back(parse_value()); skip_ws();
                if (consume(']')) break;
                expect(',');
            }
            return Json(std::move(values));
        }
        Json parse_object() {
            expect('{'); skip_ws();
            Json::object_t values;
            if (consume('}')) return Json(std::move(values));
            while (true) {
                skip_ws();
                if (done() || input_[pos_] != '"') fail("Clave de objeto esperada");
                std::string key = parse_string(); skip_ws(); expect(':');
                values[std::move(key)] = parse_value(); skip_ws();
                if (consume('}')) break;
                expect(',');
            }
            return Json(std::move(values));
        }
    };

    static std::string quote(const std::string& s) {
        std::ostringstream out;
        out << '"';
        for (unsigned char c : s) {
            switch (c) {
                case '"': out << "\\\""; break;
                case '\\': out << "\\\\"; break;
                case '\b': out << "\\b"; break;
                case '\f': out << "\\f"; break;
                case '\n': out << "\\n"; break;
                case '\r': out << "\\r"; break;
                case '\t': out << "\\t"; break;
                default:
                    if (c < 0x20) out << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(c) << std::dec;
                    else out << static_cast<char>(c);
            }
        }
        out << '"';
        return out.str();
    }
    void dump_to(std::ostringstream& out, int indent, int depth) const {
        const auto pad = [&](int d) { for (int i = 0; i < d * indent; ++i) out.put(' '); };
        if (is_null()) { out << "null"; return; }
        if (is_bool()) { out << (std::get<bool>(value_) ? "true" : "false"); return; }
        if (is_number()) { out << std::setprecision(15) << std::get<double>(value_); return; }
        if (is_string()) { out << quote(std::get<std::string>(value_)); return; }
        if (is_array()) {
            const auto& a = std::get<array_t>(value_);
            if (a.empty()) { out << "[]"; return; }
            out << '[';
            for (std::size_t i = 0; i < a.size(); ++i) {
                if (i) out << ',';
                if (indent > 0) { out << '\n'; pad(depth + 1); }
                a[i].dump_to(out, indent, depth + 1);
            }
            if (indent > 0) { out << '\n'; pad(depth); }
            out << ']'; return;
        }
        const auto& o = std::get<object_t>(value_);
        if (o.empty()) { out << "{}"; return; }
        out << '{';
        std::size_t i = 0;
        for (const auto& [key, value] : o) {
            if (i++) out << ',';
            if (indent > 0) { out << '\n'; pad(depth + 1); }
            out << quote(key) << (indent > 0 ? ": " : ":");
            value.dump_to(out, indent, depth + 1);
        }
        if (indent > 0) { out << '\n'; pad(depth); }
        out << '}';
    }
};

} // namespace shorts_factory
