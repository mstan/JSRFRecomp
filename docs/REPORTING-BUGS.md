# Reporting JSRF bugs

JSRF is an early beta and has not been exhaustively playtested or tested end to end.
[Open a GitHub issue](https://github.com/mstan/JSRFRecomp/issues/new) with:

- Release version and supported game revision.
- Operating system, CPU, GPU and controller.
- Area or mission, selected mods, steps to reproduce, expected behavior and actual behavior.
- A screenshot or short recording when useful, plus the diagnostic report below.

## Create one diagnostic ZIP

Open **Create Diagnostic ZIP.cmd** in the extracted game folder, then attach
the selected ZIP to your report. This also works after a freeze or forced close;
you do not need to restart the game or find individual files.

If a crash report window appears, its **Copy diagnostic ZIP** button creates
the same bundle.

The shareable ZIP is saved under **`data/diagnostics/crash-reports/`**. It
contains diagnostic logs, build and mod settings, recorded controller inputs
and starting save data where available. Console signing secrets, original
game files and raw private logs are excluded. An interrupted recording keeps
its valid input records and reports any incomplete tail.

## If the problem does not crash

Use the same diagnostic ZIP action. Include the reproduction steps and a
screenshot or recording when useful. **Crash and input logs** is enabled by
default on the launcher's Mods page; an explicit saved off choice is retained.

On Linux, run the AppImage with `--export-diagnostics` to create the same ZIP
and open its folder. Diagnostics are kept in the external application-data
directory described in the [save and configuration guide](PLAYING.md#saves-settings-and-updates).

## What not to upload

Do not upload **`PRIVATE-DO-NOT-SHARE`**, the complete `data` folder, original
game files, console keys or EEPROMs. The private directory may contain original
saves, console identity/signing material and raw logs. Use the crash dialog's
diagnostic ZIP action rather than zipping the complete diagnostic session yourself.
