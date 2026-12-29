# Relay for Windows

[Download Relay 1.3.2 for Windows x64](https://github.com/huassaf/Relay/raw/refs/heads/main/downloads/Relay-Windows-x64.zip) · [Quick start](Start-Here.txt) · [Recovery](#recovery) · [Updates](#updates)

Relay keeps separate local Riot Client profiles for one Windows user. Give each a nickname, region label, account icon and optional game and custom tags. Pick a profile in the main window or the tray. Relay can ask the Riot Client to exit when you switch accounts. It waits for games to close and asks you to confirm a queued switch before continuing. A single explicit click on **Force end client** ends the verified client immediately. Relay leaves games and Vanguard alone.

<img src="docs/Accounts.png" alt="The account list with a selected NA profile and a 2FA alert on an EU profile" width="408"> <img src="docs/Tray.png" alt="Quick switch tray menu" width="219">

These screens use sample names. They were rendered by the app's drawing code under Windows emulation. Fonts can differ on Windows.

## New in 1.3.2

Choose **Settings → Check for updates**. Your saved profiles, icons and tags carry over unchanged.

### Switching while Riot is open

The two actions are **Cancel switch** and **Force end client**. **Force end client** stops the verified client in one click, even if the window is hidden. There is no second prompt. This can interrupt downloads or lose unsaved changes. To close normally, use **Exit** from Riot’s tray menu. Avoid signing out if you want the session remembered.

- **Wait for me** keeps the client running until you take action.
- **Ask Riot to exit** optionally sends one normal close request to a verified client window. Some clients minimize instead. Both settings show the same two buttons immediately. A timer never forces a stop.
- If League, the League lobby, VALORANT or another supported game is open, Relay disables the force button. Close the game and its lobby yourself. Relay waits for confirmation. If the verified client is still there, **Force end client** also confirms the switch. If Riot exited too, choose **Yes, switch**. Relay checks again before acting.

<img src="docs/ClientStillOpen.png" alt="Two choices while Riot is open" width="408"> <img src="docs/Waiting.png" alt="Force end client disabled while the League lobby is open" width="408">

### League and VAN 59

If League reports VAN 59, open **Settings → Switching options → Restart Riot**. This restarts the client for the current account without moving profile folders. Prefer **Exit** in Riot’s tray menu for a clean restart. If the client stays open you can choose **Force end client**. Then launch League and test in Practice Tool.

Relay waits for the old client and its helpers to leave, then checks that the Vanguard service and driver have stopped changing state. A switch normally waits 1.5 seconds from the first clear scan, or 2.5 seconds after an explicit forced stop. If a running component stopped, Relay gives it at least four seconds. A transition that lasts 15 seconds cancels the switch with the original profile in place. These intervals are Relay safeguards. They cannot verify communication between Vanguard and Riot.

**Settings → Check setup** shows the current Windows status of vgc and vgk and, if available, snapshots before exit and before relaunch. The history stays in memory only until Relay quits. With [Vanguard Pre-Check](https://support.riotgames.com/en-us/riot/performance/vanguard-pre-check), a stopped component between games can be normal. Unknown means Windows could not report a state. Relay never starts, stops, reconfigures or removes Vanguard.

Riot’s [VAN 59 guidance](https://support.riotgames.com/en-us/riot/performance/error-van-59/) covers startup and client communication problems. The code alone does not show which component failed. If restarting the client fails, follow Riot’s Vanguard reinstall and restart instructions before considering game reinstallation.

<img src="docs/Confirmation.png" alt="Post-game confirmation" width="408"> <img src="docs/Restart.png" alt="Restart Riot on the same account" width="408">

### After switching

- **Stay in tray** keeps quick switching available, releases cached portraits when hidden and allows optional sign-in checks. If **Close to tray** is disabled, this becomes **Keep Relay open**.
- **Quit Relay** exits the switcher once Windows starts the new client. This removes the tray shortcut and skips automatic sign-in checks. Reopen Relay to switch again. A failed launch leaves Relay available for recovery.

<img src="docs/Switching.png" alt="Switching options showing Restart Riot and the tray setting" width="408">

The preferences apply when switching between existing accounts. Adding a profile or reopening the selected one does not trigger automatic close or quit. To check Relay's own memory, look for `Relay.exe` on the **Details** tab of Windows Task Manager. A group in **Processes** can include the client that Relay launched.

For each shutdown, Relay limits targets to the signed Riot Client launcher and client UI in the selected installation. It checks Windows user and session, executable, publisher, process ID and start time. It rechecks for games and patchers before each force action. No process tree, service or renderer is targeted. The Windows Restart Manager shutdown path was removed. If the client changes, has insufficient permissions or fails verification, exit it manually. Canceling a switch cannot recall a close request already sent.

## Account icons and tags

### Choose an account icon

1. Open **… → Choose icon** on an existing account or choose **Add account → Choose icon**.
2. Pick **League champions** (173 portraits) or **VALORANT agents** (30 portraits). Start typing a name. Try `kaisa`, `dr mundo` or `kayo`. Each tab keeps its own search and page until you leave the picker. Searches ignore capitalization, spacing and punctuation, with names starting with your query shown first.
3. Click a portrait or press **Enter** in the search field to choose the first result on the displayed page. The six landscape icons remain available under **Originals**. Use **Ctrl+F** to focus search, the wheel or **Page Up/Down** to browse, and **Esc** to go back without making a selection.
4. Review the icon next to **Account icon** and choose **Save**. Choosing an icon leaves game tags alone. Relay still launches only the Riot Client.

<img src="docs/Champions.png" alt="Champion icons matching ka" width="408"> <img src="docs/Agents.png" alt="The VALORANT tab with Jett selected" width="408">

Search is local. The app embeds all portraits and game logos in the executable and caches up to 28 decoded images in memory. There is no artwork download, background sync or disk cache. New portraits can ship with app updates.

### Game and custom tags

1. Choose **…** on an account, or use **Add account** for a new one.
2. Under **Games**, choose **League of Legends**, **VALORANT**, both or neither. The labels help organize your list. Switching still opens only the Riot Client.
3. In **Custom tags**, enter up to eight labels separated by commas, such as `Main, Ranked, Mid lane`. Each can use up to 24 UTF-16 units. Spaces inside a tag are fine. Repeated labels are combined, and typing a full game name selects the corresponding game. Remove a custom tag by deleting its text. Select a game again to clear it.
4. Choose **Save**. Once any visible account has tags, use **Filter tags** in the main window. Choose a game or custom tag, then **All accounts** to reset the filter. The tray always shows all unarchived profiles.

<img src="docs/Tags.png" alt="Edit account showing League of Legends, VALORANT and the custom tags Main and Ranked" width="408">

The tray abbreviates game names to **LoL** and **VAL**. A count like **+3** means more tags are saved. Open the editor to see them all. Tags stay in the local Relay catalog. They do not rename a Riot account or change its files.

**Compatibility.** Relay reads existing 1.0.x and 1.1.0 catalogs. Saving a champion or agent icon requires Relay 1.2.0 or later to reopen the catalog. To use 1.1.0 again, switch all portraits back to Originals first, including any on archived accounts. Restore those accounts from Settings to edit them. For 1.0.x, also clear every game and custom tag.

## First run

Use Windows 10 (1607 or newer) or 11 on an x64 PC with a standard local user profile and the official Riot Client installed. Use a personal Windows account. Anyone with access to it could use a remembered sign-in.

1. Download the ZIP while signed in to this private repository. Extract `Relay.exe` into a short, writable folder on a local drive. Keep that filename. The GitHub download includes just the app. The versioned distribution also includes the [guide](Start-Here.txt).
2. Check the file hash below. The app has no Windows Authenticode publisher certificate, so Windows may show an unknown publisher warning. Keep Windows protection on. Stop if the hash differs or the file came from an untrusted source.
3. Sign into account A in Riot. Choose **Stay signed in**, finish any verification, then right-click Riot's tray icon and choose **Exit**. Avoid **Sign Out** when you want to keep the session.
4. Launch Relay. Choose the gear and **Check setup**. If needed, use **Browse** to pick the official `RiotClientServices.exe`. The setup test uses disposable folders, checks the client signature and inspects saved folder identities. It cannot validate a login.
5. Give the existing profile a nickname, such as *Summit*, a region label and an icon. Choose **Save & open Riot**. Verify the account inside Riot.
6. Select **Add account**, provide another nickname and choose **Add & open Riot**. Exit Riot from its tray icon when prompted. Sign into account B in the fresh profile, again using **Stay signed in**.
7. Switch back to A and then to B. Check each Riot ID before playing. If the same account appears twice, stop and see [Recovery](#recovery).

Run this from the extracted folder in PowerShell.

```powershell
Get-FileHash .\Relay.exe -Algorithm SHA256
```

Expected SHA-256 for the distributed 1.3.2 executable

```text
5bcc9531174e7b28ca022feb0e2cd6dc0779b6524133c0454062e6dbe02add6d
```

## Switching and appearance

- Choose **Switch** or select an account in the tray. Finish any game and confirm the destination when asked. **Cancel switch** or **Esc** cancels the queued operation.
- **Selected** means the profile currently in Riot's normal folder. A region is a label only. It cannot transfer an account or select a different server on Riot's behalf.
- Use **…** to edit a nickname, icon or label. Archive an inactive profile to hide it. Restore it from **Settings → Archived**. Archiving preserves local data, including any cache. There are up to 50 slots including archived accounts.
- The gear offers Dark, Light and OLED Black, eight accent colors and a custom color picker. **Close to tray** appears once at the bottom of the accounts screen. Turn it on to hide Relay when clicking × or off to quit on ×. **Quit Relay** in Switching options always takes effect after a successful switch.
- Tab or arrow keys navigate controls. Enter activates the focused control. Escape goes back or cancels a queued switch.

<details>
<summary>View settings</summary>

<img src="docs/Settings.png" alt="Appearance, sign-in checks, switching options and update controls" width="408">

</details>

## Sign-in and 2FA

Only enter passwords and codes in Riot. **Stay signed in** and remembering a verification are separate choices. If Riot offers **Remember this app for 30 days**, use it only on a device you trust. Riot can require verification again at any time.

- Relay can briefly check a visible Riot window after launch for a password field or familiar English verification prompts. Disable this under **Settings → Check for sign-in prompts**. You can also open the selected profile's **… → Check now** with Riot visible.
- **Sign-in prompt** or **Check 2FA** means Relay saw a possible prompt. Complete it in Riot. Choose **Verified 2FA today** to reset the local reminder, or **Clear alert** to dismiss a stale warning.
- The reminder starts only when you mark verification. It warns after 27 days and shows **2FA may be due** after 30 days. It estimates elapsed time. It does not know when a server session will expire.
- A hidden, translated or changed login screen may go undetected. No alert is no guarantee of a valid session. Relay cannot validate inactive accounts online, fix an expired session or bypass 2FA.

## Updates

Choose **Settings → Check for updates**. Your default browser opens the [signed update package](https://github.com/huassaf/Relay/raw/refs/heads/main/updates/Relay.relayupdate) from this private repository's main branch. Sign in to GitHub in that browser if prompted. Relay needs no GitHub token.

Keep Settings open. Allow the browser to save to your Windows Downloads folder. Relay watches for a new matching download for up to 90 seconds. Confirm the newer version to install and restart. If the download goes elsewhere, choose **From file**. Each check downloads the small package even when the version is current. There are no scheduled checks.

Relay checks an ECDSA P-256 signature over the version and executable with its built-in public key. It rejects malformed files and never installs a version older than or equal to the running one. This check is separate from Windows publisher signing.

**Cleanup.** Relay stages the update beside the app and temporarily uses a copy of the running version for replacement and rollback. It attempts to restore the previous build if Windows cannot launch the new executable. After initialization the new app removes the old copy by its exact SHA-256. If Windows holds a lock, a small `Relay.cleanup` receipt lets it retry on the next launch of the same build. Relay also removes the verified new download when handled automatically. Manually selected files, pre-existing downloads, personal profiles, preferences and game data are excluded. A browser block, interrupted update or persistent file lock can leave a file behind.

## Privacy and storage

| Location | What lives there |
| --- | --- |
| `%LOCALAPPDATA%\Riot Games\Riot Client` | The profile currently available to Riot |
| `%LOCALAPPDATA%\RelaySwitcher\Profiles\slot-N` | Other whole local client profiles, including archived ones |
| `%LOCALAPPDATA%\RelaySwitcher\accounts.rly` | Nicknames, region labels, game and custom tags, icons, folder IDs, settings, alerts, reminder dates and any pending switch |
| `%LOCALAPPDATA%\RelaySwitcher\switching.bin` | Two switching preferences in a separate 12-byte file once changed |
| Folder containing `Relay.exe` | Portable app and temporary update files |

Relay renames whole folders on the same disk. It does not parse or export Riot session files. Riot's own data can include remembered sessions, preferences, logs and caches. These folders rely on your Windows user permissions. Keep them private and out of sync folders. Separate profiles can take more space as Riot writes caches. Updates never purge them.

There is no telemetry, background update service, in-game overlay or game-process injection. Visible prompt checks use Windows accessibility metadata with fixed conditions, without retrieving field values or capturing screenshots. Relay checks the local publisher signature on the launcher. When idle, the app waits for Windows messages. Timed work is limited to pending switches, brief prompt checks, requested downloads and cleanup retries.

## Recovery

1. Finish any game, exit Riot completely and close other account switchers. Never run Relay alongside another utility that changes Riot profiles.
2. If a switch was interrupted, reopen Relay **before** starting Riot. It checks the recorded folder identities. A half-finished swap can be restored when the active path is empty. A completed swap can be recognized even if the catalog was not finalized.
3. Use **Settings → Check setup**. A missing or changed folder, junction, catalog problem or ambiguous exchange stops the switch. Keep both Local AppData locations intact. Do not delete the catalog, merge directories or change slot numbers. Record only the message and affected slot number when requesting help.
4. If the wrong Riot ID appears, exit Riot and verify your selected nickname. If it keeps happening, pause switching. Riot can change how it stores a session. Sign in normally in the official client while the issue is investigated. Never share a profile directory, password or code.
5. If an app update fails, quit Relay from its tray, reopen it and retry from a local writable folder. If needed, extract a fresh verified build into a new folder, leaving both Local AppData locations untouched. **From file** also accepts a previously downloaded signed package.

To stop using Relay, switch to the profile you want to leave active, then quit Relay. Riot can keep using that folder. Removing the portable executable leaves parked profiles on disk. Keep the profile data if you plan to use it again.

## Build and verify

The release is a native C++17 Win32 application using Windows system libraries. Zig 0.14.1 was used for the x64 build. No compiler is needed to run it.

- On Windows with Zig on PATH, run `build.cmd`, then `test.cmd`. Use `test.cmd ui` on a disposable Windows setup with Riot closed for the window and tray checks. The app's own `Relay.exe --self-test` returns zero on a successful temporary-folder exchange and recovery test.
- From a POSIX shell with Zig, run `./build.sh` to cross-compile. Set `ZIG` to a full executable path if needed. Run `./test.sh` with a C++17 compiler for the portable engine and layout tests.
- To rebuild the download from the already signed package, use Python 3 with `cryptography` and run `python portable.py --distribution build/dist`. This verifies the signature and guide hash, then exports the repository download and the versioned ZIP. No private key is needed for this step.

The 1.3.2 checks cover 10,000 simulated switches, 1,000 temporary folder exchanges, 203 portrait entries, 3,021 layouts and 3,000 accent combinations. Tests under Windows emulation include a refusing window, one-click force controls, post-game confirmation, stale client IDs, game startup races, simulated Vanguard service transitions and a disposable child process. The signed package was verified by both the previous and current update verifiers. These tests do not reproduce a live League session or prove that VAN 59 is fixed on a particular PC.

### Artwork

Portraits and game marks belong to Riot Games. Champion art comes from [Data Dragon](https://developer.riotgames.com/docs/lol#data-dragon) 16.24.1. Agent portraits come from [Valorant-API](https://valorant-api.com/). The two logo shapes come from [Simple Icons](https://simpleicons.org/) v14. Relay is a personal fan project.

The normal build uses the checked-in `artwork.bin` and `artwork.h`. To refresh the bundled set, install Node.js with `sharp` in a separate build environment. Prepare a directory with the following files and run `node pack_icons.cjs DIRECTORY`.

- Save [the English champion list](https://ddragon.leagueoflegends.com/cdn/16.24.1/data/en_US/champion.json) as `lol.json`. Put the matching Data Dragon `img/champion` files under `lol/`, retaining each `image.full` filename.
- Save [playable agents](https://valorant-api.com/v1/agents?isPlayableCharacter=true) as `valorant.json`. Save each `displayIcon` as `val/{uuid}.png`.
- Save the Simple Icons v14 SVGs for [League](https://cdn.jsdelivr.net/npm/simple-icons@v14/icons/leagueoflegends.svg) and [VALORANT](https://cdn.jsdelivr.net/npm/simple-icons@v14/icons/valorant.svg) as `lolLogo.svg` and `valLogo.svg`.
- Preserve all existing portrait IDs, even if a roster changes. Compare the generated entries to the previous version and run the tests before signing. IDs use the numeric champion key or an agent UUID prefix, independent of the list order.

## Maintaining the private update channel

1. Keep the signing key outside this project. Never commit a key, local account information, the signing backup or any Riot data. Keep `update_public.h` stable so existing installations recognize future updates.
2. Increase `releaseNumber` in `version.h` using major × 1,000,000 + minor × 1,000 + patch. Update the product version in `relay.rc` and the assembly version in `relay.manifest`.
3. Build, test and review the resulting executable. From the project root run `python release.py --key PATH_TO_PRIVATE_PEM`. Update the version and executable SHA-256 in this guide and `Start-Here.txt`.
4. Run `python portable.py --distribution build/dist`. Verify the Windows tests against the new signed package. Commit the reviewed source, docs, `downloads/Relay-Windows-x64.zip` and `updates/Relay.relayupdate` together on the private main branch.
5. Test **Check for updates** from an earlier build on a disposable account, including restart and cleanup. The app reads the stable package on main. A GitHub Releases entry is optional.

Relay is an independent personal utility. Riot Games does not supply or endorse it. Client changes can affect compatibility.
