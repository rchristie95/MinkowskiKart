#!/usr/bin/env bash
set -e

package_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
export SUPERTUXKART_DATADIR="$package_dir/share/supertuxkart"
exec "$package_dir/bin/MinkowskiKart" "$@"
