#!/usr/bin/env bash
set -eo pipefail

executable=$1
output=$2
version=$3
icon="$(dirname -- "$0")/supertuxkart_256.jpg"
control="$(dirname -- "$output")/control.nacp"
nacptool --create "Minkowski Kart" "Minkowski Kart contributors" "$version" "$control"
elf2nro "$executable" "$output" --nacp="$control" --icon="$icon"
rm "$control"
