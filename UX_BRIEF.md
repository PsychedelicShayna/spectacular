# Spectacular UI/UX brief (owner-dictated, 2026-08-03)

Authority: this file records the owner's brief verbatim in intent. Where it conflicts with
older plan artifacts, this wins. Screenshots referenced live in ~/Pictures.

## 1. Two button categories, cleanly separated

Global controls (both viewer and editor), in this exact order, left to right:

1. **Capture split button** (far left, primary action, anchor of the layout)
   - Main portion starts the currently selected capture mode immediately.
   - Dropdown arrow (right ~10% of the button) opens a *sticky* submenu: it does not close
     when a submenu item is clicked; only an outside click or re-clicking the button closes it.
   - Submenu contents: capture types (screenshot working, video recording, GIF stub),
     a divider, then the capture settings for the selected type.
   - Selecting a type makes it the primary action and persists until changed.
   - Non-capture settings (Help, application configuration) do NOT belong in this submenu.
2. Copy
3. Open
4. Save
5. Save As
6. Export
7. Hooks
8. OCR
   - separator -
9. Edit Mode toggle - left-aligned for now (not right), visually separated so it reads as a
   central mode change ("gravity"). Right-alignment caused clipping when tiled.

Rationale from the owner: capture -> copy -> open -> share is the real usage order.

Editor-only toolbar (new bar, below the tab bar), in this order:

1. Insert Image (file -> new layer)
2. Paste Image (clipboard -> new layer, Ctrl+V)
3. Embed Image (file -> burned into the selected layer, no new layer)
4. Paste Embedded (clipboard -> burned into selected layer, Ctrl+Shift+V)
5. New Image Tab (renamed from New Canvas)
6. Undo / Redo

Removed from the viewer entirely (editor-only concerns): Paste Image, Insert Image,
New Canvas, Save As.

Header behaviour: as the window narrows, shared buttons collapse to icons progressively;
the mode button always keeps its text.

## 2. Layout regions (from the annotated screenshot 1671)

- Cyan: global controls toolbar (top).
- Yellow: tab bar, shared by both modes, directly beneath the top bar.
- Green (left): editor-only tool icon bar, slides in from the left.
- Magenta: new editor-only controls toolbar, slides down from the tab bar.
- Red (bottom): existing bottom bar - colours plus more stats (canvas resolution etc).
- Blue: layers panel, slides up from the bottom.
- Right column, top to bottom: **image history grid**, **tool-properties panel**, **layers panel**.
  The history grid is always visible in BOTH modes. In viewer mode it owns the whole column;
  in editor mode the properties and layers panels occupy the lower portion and the grid must
  NOT resize or reflow - it just becomes a shorter scrollable area.
- Animations: layers panel slides up from the bottom, the editor toolbar slides down from the
  tab bar, the tool bar slides in from the left.
- New tool-properties panel: tool and smart-object properties move here from the bottom bar,
  with room for a real inline colour picker (gradient map + slider, no dialog) and future
  per-tool properties such as arrow heads.

## 3. Save As behaviour

- Suggested path: computed in memory from the filename format plus the global default
  directory, for a capture not yet written to disk.
- Written path: where a document actually lives on disk.
- Save As opens at the active tab's written path if it has one, else the suggested path.
- Once a tab has been saved elsewhere, new captures created while that tab is active inherit
  that directory as their suggested start. Switching tabs switches the starting directory.
- Unsaved tabs never propagate their suggested (unwritten) directory to new captures.

## 4. Tools: numbering and grouping (Excalidraw parity)

Shared mapping across screenshot mode and editor mode:

1 select, 2 rectangle, 3 diamond, 4 ellipse, 5 arrow, 6 line, 7 pencil, 8 text, 9 image, 0 eraser

- Pressing a number again cycles that slot's variants (rectangle/diamond/ellipse style
  grouping, pencil/highlighter, text horizontal/vertical, etc).
- Slot 1 in screenshot mode must select the crop/area-selection tool; pressing 1 again
  switches to selecting a smart object. Currently 1 does nothing in screenshot mode - bug.
- No number for pan: middle-mouse drag pans, everywhere.

## 5. Input conventions

- **Middle-click drag = pan.** Universal in image editors; adopt it.
- Move-any-layer-without-selecting moves to **Shift+Right-click** (keep the feature).
- **Ctrl+Wheel = zoom**, the norm everything else follows.
- Right-click, when a colour-capable tool is active, opens a Flameshot-style colour wheel
  around the cursor for fast preset swapping. With the crop/area tool active, right-click
  keeps its scope-cycling meaning.

## 6. Right-click scope cycling - corrected semantics

Only *expand* the scope when the right-click lands **inside** the current selection.
Clicking outside it prioritises snapping to whatever window is under the cursor.

- Click inside current selection -> promote one step (window -> monitor -> all screens).
- Click outside current selection -> snap to the window under the cursor; if no window can
  be identified, fall back to that monitor, then all screens.
- At maximum scope (all screens), treat it as a rectangular selection: a further right-click
  inside it re-selects the window under the cursor, looping the cycle.
- Moving between two windows must keep the scope at "window" and only change which window.

## 7. Zoom and canvas void

- Remove the artificial minimum zoom; allow zooming out until the whole canvas fits and
  further still, with loose panning freedom.
- The void around the canvas must be visually distinct and never attention-grabbing:
  sample the canvas border pixels only, normalise to greyscale, and pick a tone a fixed
  amount darker; if that clips to black, go the same amount brighter instead. A subtle
  checkerboard on top is welcome.

## 8. Layers panel

- Rows drag-reorder from anywhere in the row, not just the handle (handle is hard to hit
  and sometimes hidden).
- Smart objects must stay editable: re-selecting one shows its properties (font size,
  colour, stroke, fill, shadow) in the tool-properties panel.

## 9. Drag and drop

- History grid -> canvas: drops as a new layer. Shift+drag embeds into the current layer.
- Viewer mode: drag the displayed image out to other applications (saved or not).
- Editor mode: Shift+drag (or Ctrl+Shift+drag) the in-memory canvas out to other apps,
  ksnip-style.

## 10. Known regressions / bugs to fix

- Widget theming went white; stock Spectacle looks correct on this machine. Investigate.
- The original left tool-bar slide-in animation is gone; restore it.
- Edit-mode button overlaps the window controls when tiled.
- Dragging the layers panel wide, then switching to viewer mode, leaves large white gaps
  where editor controls used to be.
- Screenshot-mode tool numbering does not match editor mode and slot 1 is unreachable.

## 11. Reference implementations

Clone and consult: ksnip (editor, grouped tool dropdowns, drag-out of in-memory canvas)
and flameshot (colour wheel on right-click, layer list, adjustable grid).
Out of scope for now: GIF capture, timeline editing.
