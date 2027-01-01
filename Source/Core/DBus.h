/*
    DBus - the messages programs on a Linux desktop send each other, as bytes
    (decision 0045): enough of the D-Bus specification for the player to say
    what's playing and be told what to do. Writing and reading only; the
    connection is Source/App/DesktopBus.

    What comes in is never trusted: lengths, depths and kinds are checked, and
    a message that isn't right is refused whole.

    No JUCE in here.
*/

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace kp::dbus
{

// One value of any kind. `type` is its D-Bus signature: "s", "x", "as", "a{sv}", "v".
struct Value
{
    std::string type;
    std::int64_t number = 0;      // y b n q i u x t
    double real = 0;              // d
    std::string text;             // s o g, and the bytes of "ay"
    std::vector<Value> items;     // an array's, a struct's, a dictionary entry's two, and what a variant holds

    static Value string (std::string s) { return { "s", 0, 0, std::move (s), {} }; }
    static Value path (std::string s) { return { "o", 0, 0, std::move (s), {} }; }
    static Value boolean (bool b) { return { "b", b ? 1 : 0, 0, {}, {} }; }
    static Value int32 (std::int32_t n) { return { "i", n, 0, {}, {} }; }
    static Value uint32 (std::uint32_t n) { return { "u", n, 0, {}, {} }; }
    static Value int64 (std::int64_t n) { return { "x", n, 0, {}, {} }; }
    static Value number64 (double d) { return { "d", 0, d, {}, {} }; }
    static Value strings (const std::vector<std::string>&);
    static Value variant (Value v) { return { "v", 0, 0, {}, { std::move (v) } }; }
    // A dictionary of names and values of any kind, "a{sv}", and something put in it.
    static Value dictionary() { return { "a{sv}", 0, 0, {}, {} }; }
    void put (const std::string& name, Value);
    const Value* get (const std::string& name) const;   // what's in a dictionary, out of its variant; or null
    bool operator== (const Value&) const = default;
};

struct Message
{
    enum Kind { call = 1, answer = 2, error = 3, signal = 4 };
    int kind = call;
    bool noAnswer = false;        // (a call that doesn't want one)
    std::uint32_t serial = 0, answerTo = 0;
    std::string path, interface, member, errorName, destination, sender;
    std::vector<Value> body;
    // The value at `k`, if it's there and of that type.
    const Value* at (size_t k, const char* type) const { return k < body.size() && body[k].type == type ? &body[k] : nullptr; }
};

std::string encode (const Message&);

// The first message in `bytes`. More: it isn't all there yet. Bad: it isn't a message, and nothing after it can be read.
enum class Read { done, more, bad };
Read decode (const std::string& bytes, Message&, size_t& used);
inline constexpr size_t longest = 1 << 20;   // bytes in a message; the player is never sent one so long

// Text as the bus takes it: one that isn't UTF-8, or has a nought in it, gets its sender thrown off.
std::string clean (const std::string&);

// Where the bus listens, from DBUS_SESSION_BUS_ADDRESS: "unix:path=/run/user/1000/bus,guid=...;...".
// Each place that's a socket; one that isn't a file (Linux's abstract ones) begins with '\0'.
std::vector<std::string> sockets (const std::string& address);

} // namespace kp::dbus
