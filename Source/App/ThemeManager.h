/*
    ThemeManager - View > Theme Manager... (decision 0033, Kalibre's 0244):
    every theme as a small picture of the player, its own and the user's; a
    click uses it. New Theme and Edit show the Theme Creator in the same
    window: a colour for each part of the player, a name, and what it'll look
    like as it's made.

    The user's themes are files, one each, in the Themes folder beside the
    settings, as plain words ("window #23272E" a line): Kalibre's own files,
    so a theme made there can be copied here, and the other way.
*/

#pragma once

#include "Dialogs.h"

#include <optional>

namespace kp
{

namespace themefiles
{
void useFolder (const juce::File&);             // where they are: Themes, in the settings' folder
juce::File folder();
std::vector<theme::Making> load();              // by name; one that can't be read is left out
bool save (const theme::Making&);               // false: it couldn't be written
bool remove (const juce::String& name);
juce::String text (const theme::Making&);
std::optional<theme::Making> read (const juce::String& text);
// A name no other theme has, nor its file: "Mine", "Mine 2"...
juce::String freeName (const juce::String& wanted);
} // namespace themefiles

// The theme the settings keep, with the user's own there to be it: called once, as the player starts.
void useKeptTheme (Settings&);
// Used, and kept in the settings; `say`: with a message.
void chooseTheme (Context&, int place, bool say);

class ThemeManagerView : public juce::Component, public dialogs::AsksToClose
{
public:
    explicit ThemeManagerView (Context&);
    ~ThemeManagerView() override;               // the player quitting: what's being made is kept

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;         // the theme, or the text's size
    bool keyPressed (const juce::KeyPress&) override;
    void closing (std::function<void()> then) override;   // asks first when there's something to save

    void newTheme();                            // from the one in use
    void edit();                                // the one in use, when it's the user's
    void askToDelete();
    void deleteTheme();                         // the one in use
    bool save();                                // false: it couldn't be
    void cancel();
    bool making() const { return draft.has_value(); }
    bool changed() const { return draft && *draft != opened; }

    // What's being made (tests too).
    const theme::Making* beingMade() const { return draft ? &*draft : nullptr; }
    void choose (int role);
    void setColour (juce::Colour, bool settled);

private:
    class Card;
    class Grid;
    class Roles;
    class Picker;
    class Preview;

    Context& ctx;
    std::optional<theme::Making> draft;
    theme::Making opened;
    juce::String editing;                       // the name it was saved under; empty: a new one
    int before = 0, role = 0, shownAt = -1;     // the theme in use before; the colour being changed; the draft's place among the user's

    std::unique_ptr<Grid> grid;
    std::unique_ptr<Roles> roles;
    std::unique_ptr<Picker> picker;
    std::unique_ptr<Preview> preview;
    juce::Viewport scroll;
    theme::HouseButton newButton, editButton, deleteButton, cancelButton, saveButton;
    juce::Label hint, nameLabel, roleName, roleTip, codeLabel, previewLabel, note;
    juce::TextEditor name, code;

    void show();                                // the draft in place among the user's, and used
    void begin (theme::Making, const juce::String& savedAs);
    void refresh();
    void use (int place);                       // all of the player in it, not yet kept
    int place (const juce::String& name) const;
};

} // namespace kp
