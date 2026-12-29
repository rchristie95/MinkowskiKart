# Privacy policy

The privacy policy for all platforms and stores is the page [`docs/privacy.html`](../docs/privacy.html), published as

https://rchristie95.github.io/MinkowskiKart/privacy.html

Enter this address in Steamworks and in the Google Play Console. Keep the text in one place only, and change it before a build that stores or sends anything new.

## What the text is based on

Look at these places when something changes:

| Statement | Place in the source |
|---|---|
| Nobody outside of the local network is contacted | `src/online/hosted_service.hpp` (`HOSTED_SERVICE_AVAILABLE` is false), `enable_internet` and the empty lists of STUN servers in `src/config/user_config.hpp`, `<AddonServer>` and `<stun>` in `data/stk_config.xml` |
| No hardware reports | `m_hw_report_enable` in `src/config/user_config.hpp` is false, and no menu switches it on |
| No Discord | `m_discord_client_id` is "-1", see `src/io/rich_presence.cpp` |
| Folder of the user files | `FileManager::checkAndCreateConfigDir()` in `src/io/file_manager.cpp` |
| Crash reports stay on the computer | `src/utils/crash_reporting.cpp` |
| What is sent in a local network | `src/network/protocols/client_lobby.cpp` |

On Android, the game uses these permissions: internet and network state for races in the local network, Bluetooth for controllers, vibration. Storage is used for the files of the game itself.
