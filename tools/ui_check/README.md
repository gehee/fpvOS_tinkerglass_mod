# The picture check

The HUD and the menu here are drawn by this mod's own C code. fpvOS draws them on its receivers with
[kestrel-gnd](https://github.com/gehee/kestrel-gnd). This check keeps the two alike: it draws kestrel-gnd's own test scenes
(`ui/sim_scenes.cpp`) with both and compares the pictures, with the rules kestrel-gnd uses between its two engines
(`tools/ui_sim_sheet.cpp`: a shift of 2 pixels and small differences of colour are let through).

```sh
tools/ui_check/run.sh ~/src/kestrel-gnd                         # everything, about half a minute
UI_CHECK_ONLY=menu_ tools/ui_check/run.sh ~/src/kestrel-gnd      # only the scenes whose names start so
```

It needs Docker and a clone of kestrel-gnd at the commit in `KESTREL`. The result is `.local/ui-check/index.html`: each scene
with fpvOS's picture and this mod's, differences boxed in red, those with a reason in amber. It exits 1 if any is red.

- **`exceptions.txt`** is where the two may differ, and why. A reason is something that these goggles do not have or measure,
  or that the scenes play otherwise here. A difference that only waits for a fix is not one: fix it.
- **`KESTREL`** is the commit of kestrel-gnd this mod is held to. To follow a newer fpvOS, change it, run the check and bring
  what turns red into line.
- Under an exception the check sees nothing, such as a renamed row of RADIO where these goggles' rows are not greyed. The
  rows' names and order are therefore also held by `test_as_fpvos` in `test/fpvos_ui_menu_test.c`: keep that list as
  kestrel-gnd's `ui/menu_rows.cpp`.
- **`scenes.cpp`** plays the scenes; **`mod_side.c`** gives their figures to the mod's drawing code. It is that code itself
  (`service/fpvos_ui_hud.c`, `service/fpvos_ui_menu.c`), not a copy. How `service/fpvos_ui.c` turns what the radio says into
  figures, and the goggles' display, are not covered.

In the file names of the pictures, `ar9311` is fpvOS's and `vrxpro` this mod's: the comparison tool's own names.
