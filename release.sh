#!/bin/sh
# Publikuje zbudowana wersje. Uzycie: ./release.sh "opis zmian"
set -e
cd "$(dirname "$0")"
V=$(sed -n 's/^#define LMU_VERSION "\(.*\)"/\1/p' src/version.h)
[ -z "$(git status --porcelain)" ] || { echo "Najpierw zapisz zmiany w git."; exit 1; }
git ls-remote origin | grep -q "$(git rev-parse HEAD)" || { echo "Najpierw wyslij commit (git push)."; exit 1; }
gh release create "v$V" build/LMU-Overlay-Setup.exe src/voice.pak --repo ManiuMK/olmu --target "$(git rev-parse HEAD)" --title "LMU Overlay $V" --notes "${1:-Poprawki.}"
