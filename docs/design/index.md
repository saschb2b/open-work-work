---
okf_version: "0.2"
odsf_version: "0.2"
---

# Design system

How Open Work Work looks and behaves, and why. This is the one place for it. Whoever changes a screen, a setting, a
mark on the battlefield or a word of the interface starts here, human or agent.

The [design site](https://saschb2b.github.io/open-work-work/design/) shows the same pages with their examples drawn
beside the rules.

## Start with your task

| You want to | Read |
|---|---|
| add, change or move a setting | [Adding a setting](patterns/adding-a-setting.md), [Options pages](patterns/options-pages.md) |
| decide between a checkbox, a pop-up and a slider | [Choosing a control](guidelines/choosing-a-control.md) |
| show something over the battlefield | [Battlefield marks](patterns/battlefield-marks.md) |
| make a new screen or dialog | [Menu screens](patterns/menu-screens.md) |
| add something 1.29.2 does not have | [Additions are opt-out](guidelines/additions-are-opt-out.md) |
| write a label, a title or a message | [Words](foundations/words.md) |
| pick a color, a size or a distance | [Color](foundations/color.md), [Type](foundations/type.md), [Layout](foundations/layout.md) |
| handle a key, Escape or a controller | [Keyboard and hotkeys](behaviors/keyboard-and-hotkeys.md), [Changes and undo](behaviors/changes-and-undo.md) |
| work on the launcher, the editor or the website | [Surfaces](foundations/surfaces.md), which says where their own rules are |
| review a change to the interface | [The rules in short](#the-rules-in-short) |

## The rules in short

1. Retail 1.29.2 is the reference. Take its frame, its place, its color and its word before you make your own.
2. Two states are a checkbox, three to eight named choices a pop-up, a range a slider.
3. A setting stands in one place, and it is the same in the main menu and in the game.
4. Labels start at one edge, controls stand in one column, and nothing touches the frame.
5. Words say what the player gets.
6. What we add to 1.29.2 is on from the start and has one switch.
7. A change applies at once. OK keeps it, Cancel and Escape take it back.
8. Never by color alone, never by sound alone, never smaller than a label.
9. No mark tells what the player can't know.
10. Colors, sizes and distances have names. Use the name, not the number.

## Foundations

- [Surfaces](foundations/surfaces.md): the five places a player meets, and what decides the look of each
- [Color](foundations/color.md): colors by what they mean
- [Type](foundations/type.md): fonts and sizes, and the smallest text we allow
- [Layout](foundations/layout.md): one left edge, one column, retail's own steps
- [Words](foundations/words.md): retail's strings first, then short plain words in one shape

## Components

- [Checkbox](components/checkbox.md): a setting with two states
- [Pop-up](components/pop-up.md): three to eight named choices
- [Slider](components/slider.md): a range whose steps have no names
- [Value](components/value.md): what can be read here but not changed
- [Button](components/button.md): starts something or opens a page
- [Heading and note](components/heading-and-note.md): words over a group, and what a player could not guess
- [Dialog](components/dialog.md): the framed box over the running game

## Patterns

- [Options pages](patterns/options-pages.md): what goes where, in which order and how much fits, with every setting
- [Adding a setting](patterns/adding-a-setting.md): from the question whether it should be one to the pictures
- [Battlefield marks](patterns/battlefield-marks.md): numbers, words, rings and pointers over the game
- [Menu screens](patterns/menu-screens.md): a new screen or dialog, from retail's parts

## Behaviors

- [Changes and undo](behaviors/changes-and-undo.md): what OK, Cancel and Escape do
- [Keyboard and hotkeys](behaviors/keyboard-and-hotkeys.md): white letters, focus and the controller

## Guidelines

- [Choosing a control](guidelines/choosing-a-control.md): from the number of states to the control
- [Additions are opt-out](guidelines/additions-are-opt-out.md): what we may add, and what is on from the start
- [Accessibility](guidelines/accessibility.md): the floor for everything we draw

## How it is kept

The pages are in the [Open Design System Format](https://github.com/saschb2b/Open-Design-System-Format): Markdown with a
header a program can read. `applies_to` names the surfaces, `symbols` the code a page is about, `tokens` the named
values and `examples` the drawings beside the page. To find the page for a piece of code, search this folder for its
name.

- `python3 tools/oww.py design` checks it all: links, examples, that every name in `symbols` still exists, and that
  colors and sizes are the ones in the code. `--write` also brings the CSS variables and the table of settings up to
  date.
- The examples show the arrangement and the look in HTML and CSS. The game itself draws its interface from Warcraft
  III's own files, so nobody writes HTML for it.
- When a rule changes, its page, its example and the code change in the same pull request. A rule nobody follows is
  worse than none.
