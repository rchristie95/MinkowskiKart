# Licence texts

- `THIRD-PARTY.txt`: the software of others in Minkowski Kart, with copyright, licence and source
- `components/`: the texts that belong to one component
- the other files: texts that several components, or pictures, models and sounds, share

The licence of the program itself (GNU GPL 3) is the file `COPYING` in the main folder. Authors and licences of pictures, models, music and sounds are in the licence files in `data` and `stk-assets`; `python tools/check-licences.py` lists files without an entry.

## Where the texts are from

All texts are copies. None was typed or changed, except for the frame of the two HTML files.

| File | Copied from |
|---|---|
| `GPL-2.0.txt`, `GCC-RUNTIME-EXCEPTION-3.1.txt` | Git for Windows (`xz`, `gcc-libs`) |
| `LGPL-2.0.txt` | OpenAL Soft (`COPYING`) |
| `Apache-2.0.txt` | Mbed TLS (`LICENSE`) |
| `MPL-2.0.txt` | the licence file of Dash Faction, the same words as in the HashiCorp files of PyCharm |
| `CC0-1.0.txt` | Wolfram, the same words as in the npm package `type-fest` |
| `CC-BY-3.0.txt` | npm package `atob` (`LICENSE.DOCS`) |
| `CC-BY-4.0.txt` | npm package `caniuse-lite` (`LICENSE`) |
| `CC-BY-SA-3.0.html`, `CC-BY-SA-4.0.html` | sections of `LICENSE.html` of LibreOffice, put into a page of their own |
| `Unicode-ICU.txt` | ICU 70.1 |
| `OFL-1.1.txt` | `data/ttf/SIL Open Font License.txt` |
| `MIT.txt` | the licence of `dnsc` without its copyright line, the same words as in ENet, libsquish and SIMDe |
| `components/libvpx.txt`, `components/libsamplerate.txt` | copies of these libraries in the Unreal Engine |
| `components/llvm.txt`, `mingw-w64-runtime.txt`, `winpthreads.txt` | llvm-mingw 20260407 |
| other files in `components/` | the sources in `lib/` and `src/`; for components without a licence file, the text at the top of their source files |

## Texts that are still missing

They were not on the computer where this folder was made. Get them from the official address, save them here under the given name, and name the file in `THIRD-PARTY.txt`.

| Text | Address | Name |
|---|---|---|
| Open Database License 1.0 | https://opendatacommons.org/licenses/odbl/1-0/ | `ODbL-1.0.txt` |
| libopenglrecorder, BSD 3-Clause | https://github.com/Benau/libopenglrecorder/blob/master/LICENSE | `components/libopenglrecorder.txt` |
| libvpx, grant of patent rights | https://github.com/webmproject/libvpx/blob/v1.12.0/PATENTS | `components/libvpx-PATENTS.txt` |
| OpenRelativity, the original file with its notice | https://github.com/MITGameLab/OpenRelativity/blob/master/MITLicense.md | `OpenRelativity-MIT.txt`, instead of the note there now |

Official addresses of the Creative Commons texts, to compare: https://creativecommons.org/licenses/by-sa/3.0/legalcode and https://creativecommons.org/licenses/by-sa/4.0/legalcode
