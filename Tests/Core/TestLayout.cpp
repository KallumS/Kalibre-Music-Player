#include "Check.h"
#include "Layout.h"

#include <cmath>

using namespace kp::layout;

TEST ("layout: presets are whole, and kept and read back")
{
    for (auto& p : presets())
    {
        CHECK (! panels (p.root).empty());
        auto back = fromJson (toJson (p.root));
        CHECK (back.has_value());
        CHECK_EQ (panels (*back), panels (p.root));
    }
    CHECK (! fromJson ("nonsense").has_value());
}

TEST ("layout: splitting, tabs, replacing, removing")
{
    Node root = Node::of ("playlist");
    CHECK (split (root, {}, Side::left, "library"));
    CHECK (root.kind == Node::Kind::row);
    CHECK_EQ (panels (root), (std::vector<std::string> { "library", "playlist" }));
    // Beside one in a row: a third part, not a nested row.
    CHECK (split (root, { 1 }, Side::right, "album art"));
    CHECK_EQ (root.kids.size(), (size_t) 3);
    CHECK_EQ (panels (root), (std::vector<std::string> { "library", "playlist", "album art" }));
    double sum = 0;
    for (auto s : root.sizes) sum += s;
    CHECK (std::abs (sum - 1.0) < 1e-9);
    // Below one: a column inside the row.
    CHECK (split (root, { 2 }, Side::below, "spectrum"));
    CHECK (root.kids[2].kind == Node::Kind::column);
    CHECK (addTab (root, { 2, 1 }, "oscilloscope"));
    CHECK (root.kids[2].kids[1].kind == Node::Kind::tabs);
    CHECK (addTab (root, { 2, 1, 0 }, "goniometer"));
    CHECK_EQ (root.kids[2].kids[1].kids.size(), (size_t) 3);
    CHECK (replace (root, { 0 }, "equalizer"));
    CHECK_EQ (std::string (panels (root).front()), std::string ("equalizer"));
    // Removing the album art leaves the column of one tabs part: it becomes the tabs.
    CHECK (remove (root, { 2, 0 }));
    CHECK (root.kids[2].kind == Node::Kind::tabs);
    CHECK (remove (root, { 0 }));
    CHECK (remove (root, { 0 }));
    CHECK (root.kind == Node::Kind::tabs);
    CHECK (remove (root, { 0 }));
    CHECK (remove (root, { 0 }));
    CHECK (root.kind == Node::Kind::panel);
    CHECK (! remove (root, {}));
}

TEST ("layout (0037): a damaged one isn't thrown at the player")
{
    CHECK (! kp::layout::fromJson (R"({"panel":5})").has_value());
    auto n = kp::layout::fromJson (R"({"tabs":[{"panel":"playlist"},{"panel":"library"}],"tab":"x"})");
    CHECK (n.has_value());
}

TEST ("layout: a panel shown beside another and hidden again leaves the layout as it was, in every preset (0039)")
{
    for (auto& preset : presets())
    {
        auto root = preset.root;
        tidy (root);
        const auto before = toJson (root);
        CHECK (! find (root, "queue"));
        CHECK (show (root, "queue", "playlist", 0.35));
        CHECK (! show (root, "queue", "playlist", 0.35));
        const auto at = find (root, "queue");
        CHECK (at.has_value());
        CHECK (hide (root, "queue"));
        CHECK (! hide (root, "queue"));
        const auto after = fromJson (toJson (root));
        CHECK (after.has_value() && panels (*after) == panels (*fromJson (before)));
    }
    // Beside tabs, not in one of them; and with no playlist, beside the first panel.
    auto tabs = Node::of ("library");
    addTab (tabs, {}, "playlist");
    CHECK (show (tabs, "queue", "playlist", 0.35));
    CHECK_EQ (find (tabs, "queue")->size(), (size_t) 1);
    auto alone = Node::of ("library");
    CHECK (show (alone, "queue", "playlist", 0.35));
    CHECK_EQ (alone.sizes[1], 0.35);
}
