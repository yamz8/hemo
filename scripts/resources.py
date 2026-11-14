#!/usr/bin/env python3
"""Writes src/resources.qrc: the QML, the icon, and every translation and
alias catalog, so a new catalog needs only its file."""
import pathlib

src = pathlib.Path(__file__).resolve().parent.parent / "src"
lines = ["<RCC>", '    <qresource prefix="/">']
lines.append('        <file alias="Main.qml">Main.qml</file>')
for qml in sorted(src.glob("*.qml")):
    if qml.name != "Main.qml":
        lines.append(f'        <file alias="{qml.name}">{qml.name}</file>')
lines.append('        <file alias="hemo.svg">../share/hemo.svg</file>')
for folder in ("i18n", "aliases"):
    for catalog in sorted((src / folder).glob("*.json")):
        lines.append(f'        <file alias="{folder}/{catalog.name}">{folder}/{catalog.name}</file>')
lines += ["    </qresource>", "</RCC>", ""]
(src / "resources.qrc").write_text("\n".join(lines))
print(len(lines) - 5, "files")
