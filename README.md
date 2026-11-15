# Hemo

![Hemo showing a lab report, with a low ferritin result explained](docs/screenshot.png)

Hemo reads blood test results. Open the PDF your lab sent, drop it on the window, paste its text, or type results in by hand. Hemo finds each result, says whether it is low, in range, or high, and explains in plain words what the test measures and what a high or low value commonly goes with.

It is made for people anywhere in the world:

- **Reports in many languages.** Hemo knows about 60 common tests (blood count, blood sugar, kidneys, salts and minerals, liver, cholesterol, thyroid, iron, vitamins, inflammation, clotting) by the names labs print them under in dozens of languages, and reads decimal commas as well as points.
- **Any units.** Results show as the lab reported them, in SI units (mmol/L, µmol/L, g/L), or in US units (mg/dL, g/dL), and switch with one key.
- **The lab's own range first.** When the report prints a reference range, Hemo judges the result against it. When it doesn't, Hemo uses a typical adult range, for any adult or for women or men.
- **Your language.** The window follows the language picked in Omarchy (Setup > Language), in all of Omarchy's 50 languages, right to left included.
- **Private.** Nothing leaves your computer. Hemo has no network code at all.

Hemo explains results in general terms. It is not medical advice and does not diagnose anything: talk to your doctor about your results.

## Reading a report

To try it, open `docs/sample-report.pdf`, a made-up report.

PDFs are read with `pdftotext` from poppler, laid out as on the page, so each result stays on its line. Text and CSV files are read as they are. A scanned PDF has no text to read; Hemo says so, and the results can be added by hand instead.

Labs lay their reports out in many ways, and Hemo reads the common ones: a row per test with the range beside it, columns of earlier results or dates (it takes the newest), results in two units side by side, two tables on one page, a block per test, ranges for women and men, values written before their names in right-to-left reports, and full-width or Arabic digits. `tests/reports/` holds made-up reports in the layouts of labs from about twenty countries, and the tests read each one.

Each result shows the line of the report it came from, so a misread is easy to spot and fix with Edit. When a report gives no unit for a result, Hemo assumes one only when the value fits just one of the test's units, and says that it did.

## Keyboard

| Keys | Action |
| --- | --- |
| Space / O | Open a lab report |
| Ctrl+V | Read results from pasted text |
| A | Add a result by hand |
| E / Enter | Edit the selected result |
| Delete | Remove the selected result |
| ↑ ↓ / K J | Move through the results |
| U | Switch units: as reported, SI, or US |
| R | Switch typical ranges: any adult, women, or men |
| Ctrl+Z / Ctrl+Shift+Z | Undo / redo |
| ? | Show the shortcuts |
| Q | Quit |

## Command line

The same reading works without a window, for scripts and agents:

```sh
hemo read report.pdf                     # one line per result
hemo read report.pdf --json --units si   # results, ranges, and verdicts as JSON
hemo markers --json                      # every test Hemo knows, its units and typical ranges
```

`--units` is `reported`, `si`, or `conventional`; `--ranges` is `any`, `female`, or `male`. Commands exit 0 on success and 1 on failure, with errors on stderr.

## Building

Hemo is C++ and Qt Quick, built with CMake:

```sh
bin/build                                  # into build/
bin/test                                   # builds, then runs the tests offscreen
cmake --install build --prefix ~/.local    # puts Hemo in the app launcher
```

It needs Qt 6 (base, declarative, svg, wayland) and poppler for PDFs.

## License

MIT. The theme follower, the language follower, and the portal file chooser come from the Omarchy apps by David Heinemeier Hansson.
