#pragma once

#include <QStringList>

// Commands that need no display. Returns the exit code, or -1 when the
// arguments ask for the window, with the files to open in `open`.
int runCli(const QStringList &arguments, QStringList &open);
// Whether the arguments are a command, decided before Qt needs a display.
bool isCommand(int argc, char *argv[]);
