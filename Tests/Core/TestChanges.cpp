// What's been changed in the files, to be undone and redone (0041).
#include "Changes.h"
#include "Check.h"

using namespace kp;

TEST ("changes (0041): a tag change is only the fields that changed, and goes back and forth")
{
    const Tags before { { "title", { "Old" } }, { "artist", { "A", "B" } }, { "genre", { "Jazz" } } };
    const Tags after { { "title", { "New" } }, { "artist", { "A", "B" } }, { "mood", { "Calm" } } };
    auto c = tagChange ("/a", before, after);
    CHECK_EQ (c.before.size(), (size_t) 2);   // title, genre
    CHECK_EQ (c.after.size(), (size_t) 2);    // title, mood
    Tags now = after;
    CHECK (applyChange (c, now, true).empty());
    CHECK (now == before);
    CHECK (applyChange (c, now, false).empty());
    CHECK (now == after);
}

TEST ("changes (0041): a field changed since is left as it is, and isn't redone either")
{
    auto c = tagChange ("/a", { { "title", { "Old" } }, { "date", { "1959" } } }, { { "title", { "New" } }, { "date", { "1960" } } });
    Tags now { { "title", { "By hand" } }, { "date", { "1960" } }, { "comment", { "Added since" } } };
    const auto since = applyChange (c, now, true);
    CHECK (since == std::vector<std::string> { "title" });
    CHECK (now == (Tags { { "title", { "By hand" } }, { "date", { "1959" } }, { "comment", { "Added since" } } }));
    CHECK (applyChange (c, now, false).empty());
    CHECK_EQ (now["title"][0], std::string ("By hand"));
    CHECK_EQ (now["date"][0], std::string ("1960"));
}

TEST ("changes (0041): steps have an end, a new one ends what could be redone, and an add-on's are joined")
{
    Changes all;
    auto step = [] (const char* title, const char* where, const char* from, const char* to)
    { return ChangeStep { title, 1, { tagChange (where, { { "title", { from } } }, { { "title", { to } } }) }, {} }; };
    all.add ({ "Edit Tags", 1, {}, {} });     // nothing changed: nothing to undo
    CHECK (all.undo.empty());
    for (int k = 0; k < 60; ++k) all.add (step ("Edit Tags", "/a", "1", "2"));
    CHECK_EQ (all.undo.size(), Changes::longest);
    all.redo.push_back (all.undo.back());
    all.add (step ("Add-on", "/a", "2", "3"), true);
    CHECK (all.redo.empty());
    all.add (step ("Add-on", "/b", "x", "y"), true);
    all.add (step ("Add-on", "/a", "3", "4"), true);
    CHECK_EQ (all.undo.back().tags.size(), (size_t) 2);
    CHECK_EQ (all.undo.back().tags[0].before["title"][0], std::string ("2"));
    CHECK_EQ (all.undo.back().tags[0].after["title"][0], std::string ("4"));
    all.follow ("/a", "/c");
    CHECK_EQ (all.undo.back().tags[0].location, std::string ("/c"));
    CHECK_EQ (all.undo.front().tags[0].location, std::string ("/c"));
}

TEST ("changes (0041): kept and read back; a step that's damaged isn't used")
{
    Changes all;
    all.add ({ "Edit Tags", 5, { tagChange ("/a", {}, { { "title", { "T" } } }) }, {} });
    all.add ({ "Rename Files", 6, {}, { { "/a", "/b" }, { "/c", "/d" } } });
    all.redo.push_back (all.undo[0]);
    Changes again;
    int bad = -1;
    CHECK (again.fromJson (all.toJson(), &bad));
    CHECK_EQ (bad, 0);
    CHECK_EQ (again.toJson(), all.toJson());
    CHECK (again.undo[1].moves == all.undo[1].moves);
    CHECK (again.redo[0].tags == all.redo[0].tags);
    CHECK (again.fromJson (R"({"undo":[{"t":"Edit Tags","w":1,"tags":[{"l":"/a","b":{"title":5},"a":{}}]},{"t":"Rename Files","w":1,"moves":[{"f":"/a","t":"/b"}]}],"redo":[]})", &bad));
    CHECK (bad > 0);
    CHECK_EQ (again.undo.size(), (size_t) 1);
    for (const char* no : { "", "[]", "{}" }) CHECK (! again.fromJson (no));
}
