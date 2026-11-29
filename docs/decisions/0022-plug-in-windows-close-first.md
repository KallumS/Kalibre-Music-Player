# 0022: A plug-in's window closes before the plug-in goes

Accepted, 29 November 2026.

Preferences > Plug-ins opened a plug-in's window that nothing kept track of.
Any change to the chain (Remove, Up, Down, Bypass) builds the chain again and
lets the old plug-ins go: a window still open was left on a plug-in that no
longer existed, and touching or closing it could crash the player. The
window also deleted the plug-in's editor without telling the plug-in, which in
Kalibre left plug-ins thinking their window was still open, so the next came
up blank (Kalibre's decision 0056). Kalibre learned both the hard way
(its 0056, 0110, 0140).

- Every plug-in window is opened through `pluginwindows::open` and kept in
  its list; one window a plug-in (opened again, it comes to the front).
- Its editor is closed with the plug-in told first (`editorBeingDeleted`),
  then deleted; the window itself goes a moment later.
- Before a new chain is made (`Plugins::beforeNewChain`, set by the
  Controller) every plug-in window is closed, and the old chain is let go of
  later, by the window's timer, as before. Quitting closes them first too.
- The window is on the screen before the plug-in's editor is put in it: a
  plug-in measures the window it's put in (Kalibre's 0110).

Tested with a plug-in made for the test: its window open, Bypass on another,
the window closed and the plug-in told before it went; quitting with one open,
the same.
