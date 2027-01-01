#include "DBus.h"

#include <bit>
#include <cstring>

namespace kp::dbus
{

namespace
{
constexpr int deepest = 16;       // arrays in structs in variants
constexpr auto none = std::string::npos;

size_t alignment (char type)
{
    switch (type)
    {
        case 'y': case 'g': case 'v': return 1;
        case 'n': case 'q': return 2;
        case 'x': case 't': case 'd': case '(': case '{': return 8;
        default: return 4;
    }
}

// Where the whole type beginning at `p` ends, or none.
size_t typeEnd (const std::string& s, size_t p, int depth = 0)
{
    if (p >= s.size() || depth > deepest) return none;
    if (std::strchr ("ybnqiuxtdsogv", s[p])) return p + 1;
    if (s[p] == 'a')
    {
        if (p + 1 < s.size() && s[p + 1] == '{')
        {
            const auto key = typeEnd (s, p + 2, depth + 1);
            if (key == none || key != p + 3 || s[p + 2] == 'v') return none;
            const auto value = typeEnd (s, key, depth + 1);
            return value != none && value < s.size() && s[value] == '}' ? value + 1 : none;
        }
        return typeEnd (s, p + 1, depth + 1);
    }
    if (s[p] == '(')
    {
        auto q = p + 1;
        if (q < s.size() && s[q] == ')') return none;
        while (q < s.size() && s[q] != ')') if (q = typeEnd (s, q, depth + 1); q == none) return none;
        return q < s.size() ? q + 1 : none;
    }
    return none;
}

// The types inside a struct's or an entry's brackets.
std::vector<std::string> inside (const std::string& type)
{
    std::vector<std::string> out;
    for (size_t p = 1; p + 1 < type.size();)
    {
        const auto e = typeEnd (type, p);
        if (e == none) break;
        out.push_back (type.substr (p, e - p));
        p = e;
    }
    return out;
}

struct Writer
{
    std::string out;
    void align (size_t n) { while (out.size() % n) out += '\0'; }
    void number (std::uint64_t v, size_t bytes)
    {
        align (bytes);
        for (size_t k = 0; k < bytes; ++k) out += (char) (v >> (8 * k));
    }
    void text (const std::string& s) { number (s.size(), 4); out += s; out += '\0'; }
    void signature (const std::string& s) { out += (char) s.size(); out += s; out += '\0'; }

    void value (const Value& v)
    {
        const char t = v.type.empty() ? 0 : v.type[0];
        switch (t)
        {
            case 'y': number ((std::uint64_t) v.number, 1); break;
            case 'n': case 'q': number ((std::uint64_t) v.number, 2); break;
            case 'b': case 'i': case 'u': number ((std::uint64_t) v.number, 4); break;
            case 'x': case 't': number ((std::uint64_t) v.number, 8); break;
            case 'd': number (std::bit_cast<std::uint64_t> (v.real), 8); break;
            case 's': case 'o': text (clean (v.text)); break;
            case 'g': signature (v.text); break;
            case 'v': signature (v.items.at (0).type); value (v.items[0]); break;
            case '(': case '{': align (8); for (auto& i : v.items) value (i); break;
            case 'a':
            {
                number (0, 4);
                const auto length = out.size() - 4;
                align (alignment (v.type[1]));       // (not counted in the length, and there for an empty one too)
                const auto from = out.size();
                if (v.type == "ay") out += v.text;
                for (auto& i : v.items) value (i);
                const auto size = out.size() - from;
                for (size_t k = 0; k < 4; ++k) out[length + k] = (char) (size >> (8 * k));
                break;
            }
            default: break;
        }
    }
};

struct Reader
{
    const std::string& in;
    size_t p = 0, end = 0;
    bool big = false, bad = false;

    std::uint64_t number (size_t bytes)
    {
        align (bytes);
        if (bad || end - p < bytes) { bad = true; return 0; }
        std::uint64_t v = 0;
        for (size_t k = 0; k < bytes; ++k) v |= (std::uint64_t) (unsigned char) in[p + k] << (8 * (big ? bytes - 1 - k : k));
        p += bytes;
        return v;
    }
    void align (size_t n) { while (p % n && ! bad) { if (p >= end || in[p] != '\0') bad = true; else ++p; } }
    std::string text (size_t size)
    {
        if (bad || end - p <= size || in[p + size] != '\0') { bad = true; return {}; }
        auto s = in.substr (p, size);
        p += size + 1;
        return s;
    }

    Value value (const std::string& type, int depth)
    {
        Value v;
        v.type = type;
        if (bad || depth > deepest) { bad = true; return v; }
        switch (type[0])
        {
            case 'y': v.number = (std::int64_t) number (1); break;
            case 'b': v.number = (std::int64_t) number (4); if (v.number > 1) bad = true; break;
            case 'n': v.number = (std::int16_t) number (2); break;
            case 'q': v.number = (std::int64_t) number (2); break;
            case 'i': v.number = (std::int32_t) number (4); break;
            case 'u': v.number = (std::int64_t) number (4); break;
            case 'x': case 't': v.number = (std::int64_t) number (8); break;
            case 'd': v.real = std::bit_cast<double> (number (8)); break;
            case 's': case 'o': v.text = text ((size_t) number (4)); break;
            case 'g': v.text = text ((size_t) number (1)); break;
            case 'v':
            {
                const auto held = text ((size_t) number (1));
                if (bad || typeEnd (held, 0) != held.size()) { bad = true; break; }
                v.items.push_back (value (held, depth + 1));
                break;
            }
            case '(': case '{':
                align (8);
                for (auto& t : inside (type)) { if (bad) break; v.items.push_back (value (t, depth + 1)); }
                break;
            case 'a':
            {
                const auto size = (size_t) number (4);
                align (alignment (type[1]));
                if (bad || end - p < size) { bad = true; break; }
                const auto last = p + size;
                if (type == "ay") { v.text = in.substr (p, size); p = last; break; }
                const auto each = type.substr (1);
                while (! bad && p < last) v.items.push_back (value (each, depth + 1));
                if (p != last) bad = true;
                break;
            }
            default: bad = true;
        }
        return v;
    }
};
} // namespace

Value Value::strings (const std::vector<std::string>& all)
{
    Value v { "as", 0, 0, {}, {} };
    for (auto& s : all) v.items.push_back (string (s));
    return v;
}

void Value::put (const std::string& name, Value v)
{
    items.push_back ({ "{sv}", 0, 0, {}, { string (name), variant (std::move (v)) } });
}

const Value* Value::get (const std::string& name) const
{
    for (auto& e : items)
        if (e.items.size() == 2 && e.items[0].text == name) return e.items[1].type == "v" ? &e.items[1].items.at (0) : &e.items[1];
    return nullptr;
}

std::string clean (const std::string& s)
{
    std::string out;
    for (size_t i = 0; i < s.size();)
    {
        const auto c = (unsigned char) s[i];
        const size_t n = c < 0x80 ? 1 : c >= 0xC2 && c <= 0xDF ? 2 : (c & 0xF0) == 0xE0 ? 3 : c >= 0xF0 && c <= 0xF4 ? 4 : 0;
        bool good = n > 0 && c != 0 && i + n <= s.size();
        std::uint32_t code = n == 1 ? c : n == 2 ? c & 0x1Fu : n == 3 ? c & 0x0Fu : c & 0x07u;
        for (size_t k = 1; good && k < n; ++k)
        {
            const auto d = (unsigned char) s[i + k];
            good = (d & 0xC0) == 0x80;
            code = code << 6 | (d & 0x3Fu);
        }
        if (good && ((n == 3 && code < 0x800) || (n == 4 && (code < 0x10000 || code > 0x10FFFF)) || (code >= 0xD800 && code <= 0xDFFF))) good = false;
        if (good) { out.append (s, i, n); i += n; }
        else { out += "\xEF\xBF\xBD"; ++i; }      // the mark for a letter that couldn't be read
    }
    return out;
}

std::string encode (const Message& m)
{
    Writer body;
    std::string types;
    for (auto& v : m.body) { body.value (v); types += v.type; }

    Writer w;
    w.out += 'l';
    w.out += (char) m.kind;
    w.out += (char) (m.noAnswer ? 1 : 0);
    w.out += (char) 1;
    w.number (body.out.size(), 4);
    w.number (m.serial, 4);
    Value fields { "a(yv)", 0, 0, {}, {} };
    auto field = [&] (int code, Value v) { fields.items.push_back ({ "(yv)", 0, 0, {}, { Value { "y", code, 0, {}, {} }, Value::variant (std::move (v)) } }); };
    if (! m.path.empty()) field (1, Value::path (m.path));
    if (! m.interface.empty()) field (2, Value::string (m.interface));
    if (! m.member.empty()) field (3, Value::string (m.member));
    if (! m.errorName.empty()) field (4, Value::string (m.errorName));
    if (m.answerTo != 0) field (5, Value::uint32 (m.answerTo));
    if (! m.destination.empty()) field (6, Value::string (m.destination));
    if (! m.sender.empty()) field (7, Value::string (m.sender));       // (the bus puts its own there; for the tests')
    if (! types.empty()) field (8, { "g", 0, 0, types, {} });
    w.value (fields);
    w.align (8);
    return w.out + body.out;
}

Read decode (const std::string& bytes, Message& m, size_t& used)
{
    m = {};
    used = 0;
    if (bytes.empty()) return Read::more;
    if (bytes[0] != 'l' && bytes[0] != 'B') return Read::bad;
    if (bytes.size() < 16) return Read::more;
    Reader r { bytes };
    r.big = bytes[0] == 'B';
    r.p = 4;
    r.end = 16;
    const auto bodySize = (size_t) r.number (4);
    m.serial = (std::uint32_t) r.number (4);
    const auto fieldSize = (size_t) r.number (4);
    if (bytes[3] != 1 || m.serial == 0 || bodySize > longest || fieldSize > longest) return Read::bad;
    const auto bodyAt = (16 + fieldSize + 7) / 8 * 8;
    if (bodyAt + bodySize > longest) return Read::bad;
    if (bytes.size() < bodyAt + bodySize) return Read::more;
    m.kind = (unsigned char) bytes[1];
    m.noAnswer = (bytes[2] & 1) != 0;
    r.p = 12;
    r.end = 16 + fieldSize;
    const auto fields = r.value ("a(yv)", 0);
    if (r.bad) return Read::bad;
    std::string types;
    for (auto& f : fields.items)
    {
        const auto& v = f.items.at (1).items.at (0);
        auto want = [&] (const char* type, std::string& into) { if (v.type != type) return false; into = v.text; return true; };
        bool good = true;
        switch (f.items[0].number)
        {
            case 1: good = want ("o", m.path); break;
            case 2: good = want ("s", m.interface); break;
            case 3: good = want ("s", m.member); break;
            case 4: good = want ("s", m.errorName); break;
            case 5: good = v.type == "u"; m.answerTo = (std::uint32_t) v.number; break;
            case 6: good = want ("s", m.destination); break;
            case 7: good = want ("s", m.sender); break;
            case 8: good = want ("g", types); break;
            default: break;                       // others are passed over, as the specification asks
        }
        if (! good) return Read::bad;
    }
    r.end = bodyAt + bodySize;
    r.align (8);
    for (size_t p = 0; p < types.size();)
    {
        const auto e = typeEnd (types, p);
        if (e == none) return Read::bad;
        m.body.push_back (r.value (types.substr (p, e - p), 0));
        if (r.bad) return Read::bad;
        p = e;
    }
    if (r.bad || r.p != r.end) return Read::bad;
    used = bodyAt + bodySize;
    return Read::done;
}

std::vector<std::string> sockets (const std::string& address)
{
    std::vector<std::string> out;
    auto split = [] (const std::string& s, char at)
    {
        std::vector<std::string> parts { "" };
        for (char c : s) if (c == at) parts.emplace_back(); else parts.back() += c;
        return parts;
    };
    for (auto& one : split (address, ';'))
    {
        if (one.rfind ("unix:", 0) != 0) continue;
        for (auto& pair : split (one.substr (5), ','))
        {
            const auto eq = pair.find ('=');
            if (eq == none) continue;
            const auto key = pair.substr (0, eq);
            if (key != "path" && key != "abstract") continue;
            std::string place = key == "abstract" ? std::string (1, '\0') : std::string();
            for (size_t i = eq + 1; i < pair.size(); ++i)
            {
                auto hex = [] (char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
                if (pair[i] == '%' && i + 2 < pair.size() && hex (pair[i + 1]) >= 0 && hex (pair[i + 2]) >= 0) { place += (char) (hex (pair[i + 1]) * 16 + hex (pair[i + 2])); i += 2; }
                else place += pair[i];
            }
            if (pair.size() > eq + 1) out.push_back (place);
        }
    }
    return out;
}

} // namespace kp::dbus
