#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Collects a download for CI: package_release.sh <folder> <file>...
# "gtk/=build/desmume" puts the file into the folder gtk.
set -euo pipefail
dist=$1; shift
mkdir -p "$dist"
for item in "$@"; do
  case $item in
    */=*) mkdir -p "$dist/${item%%/=*}"; cp "${item#*/=}" "$dist/${item%%/=*}/" ;;
    *)    cp "$item" "$dist/" ;;
  esac
done
cp license.txt "$dist/"
if [ -f "$dist/lua51.dll" ]; then
  sed -n '/^\* Copyright (C) 1994/,/^\*\*\*/p' desmume/src/lua/lua.h | sed -e '/^\*\*\*/d' -e 's/^\* \{0,1\}//' > "$dist/lua51-license.txt"
  grep -q 'Permission is hereby granted' "$dist/lua51-license.txt"
fi
cat > "$dist/README.txt" <<TXT
DeSmuME WiDeScreen

Guide:       https://github.com/$GITHUB_REPOSITORY#readme
Source code: https://github.com/$GITHUB_REPOSITORY/tree/$GITHUB_SHA
License:     GNU GPL version 2 or later, see license.txt
TXT
ls -lR "$dist"
