# Relay for Windows

[Download Relay 1.1.0 for Windows x64](https://github.com/huassaf/Relay/raw/refs/heads/main/downloads/Relay-Windows-x64.zip) · [Quick start](Start-Here.txt) · [Recovery](#recovery) · [Updates](#updates)

Relay keeps separate local Riot Client profiles for one Windows user. Give each a nickname, region label, landscape icon and optional game and custom tags. Pick a profile in the main window or the tray. If Riot or a supported game is running, Relay waits for you to exit it before switching and reopening just the Riot Client. It never force-closes a game.

<img src="docs/Accounts.png" alt="The account list with a selected NA profile and a 2FA alert on an EUNE profile" width="408"> <img src="docs/Tray.png" alt="Quick switch tray menu" width="219">

These screens use sample names. They were rendered by the app's drawing code under Windows emulation. Fonts can differ on Windows.

## New in 1.1.0

Already using Relay? Choose **Settings → Check for updates**. Your existing accounts start with no tags. You can add labels without closing Riot or signing in again.

1. Choose **…** on an account, or use **Add account** for a new one.
2. Under **Games**, choose **League of Legends**, **VALORANT**, both or neither. The labels help organize your list. Switching still opens only the Riot Client.
3. In **Custom tags**, enter up to eight labels separated by commas, such as `Main, Ranked, Mid lane`. Each can use up to 24 UTF-16 units. Spaces inside a tag are fine. Repeated labels are combined, and typing a full game name selects the corresponding game. Remove a custom tag by deleting its text. Select a game again to clear it.
4. Choose **Save**. Once any visible account has tags, use **Filter tags** in the main window. Choose a game or custom tag, then **All accounts** to reset the filter. The tray always shows all unarchived profiles.

<img src="docs/Tags.png" alt="Edit account showing League of Legends, VALORANT and the custom tags Main and Ranked" width="408">

The tray abbreviates game names to **LoL** and **VAL**. A count like **+3** means more tags are saved. Open the editor to see them all. Tags stay in the local Relay catalog. They do not rename a Riot account or change its files.

**Compatibility.** Relay reads older catalogs directly. Once you save tags, use 1.1.0 or later. Older builds cannot open a tagged catalog. Clearing all tags, including any on archived profiles, returns this version to the original file format.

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

Expected SHA-256 for the distributed 1.1.0 executable

```text
9af9ccd372d5cb655803b937cee862907dd8155a788e9f456231e2d56d66a935
```

## Switching and appearance

- Choose **Switch** or select an account in the tray. Exit the client and finish any game when asked. **Cancel switch** cancels the queued operation.
- **Selected** means the profile currently in Riot's normal folder. A region is a label only. It cannot transfer an account or select a different server on Riot's behalf.
- Use **…** to edit a nickname, icon or label. Archive an inactive profile to hide it. Restore it from **Settings → Archived**. Archiving preserves local data, including any cache. There are up to 50 slots including archived accounts.
- The gear offers Dark, Light and OLED Black, eight accent colors and a custom color picker. **Close to tray** keeps the shortcut available. Choose **Quit** in the tray to exit completely.
- Tab or arrow keys navigate controls. Enter activates the focused control. Escape goes back or cancels a queued switch.

<details>
<summary>View settings</summary>

<img src="docs/Settings.png" alt="Appearance, sign-in checks, tray options and update controls" width="408">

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

For 1.1.0 the portable tests covered 10,000 simulated switches, 1,000 exchanges in actual temporary directories, interrupted operations, invalid catalogs, 2,709 layout cases and 3,000 accent combinations. The migration tests read 50-profile catalogs generated by 1.0.1, including an interrupted switch. Separate 32-bit Windows test builds under emulation exercised the tag editor, filtered account lookup, tray list, signature checks against the x64 package with both versions of the verifier, tampered downloads and an update from a 1.0.1 test build. A live Riot sign-in, the private browser download flow, native Windows x64 execution and resource measurements still need confirmation on a Windows PC.

## Maintaining the private update channel

1. Keep the signing key outside this project. Never commit a key, local account information, the signing backup or any Riot data. Keep `update_public.h` stable so existing installations recognize future updates.
2. Increase `releaseNumber` in `version.h` using major × 1,000,000 + minor × 1,000 + patch. Update the product version in `relay.rc` and the assembly version in `relay.manifest`.
3. Build, test and review the resulting executable. From the project root run `python release.py --key PATH_TO_PRIVATE_PEM`. Update the version and executable SHA-256 in this guide and `Start-Here.txt`.
4. Run `python portable.py --distribution build/dist`. Verify the Windows tests against the new signed package. Commit the reviewed source, docs, `downloads/Relay-Windows-x64.zip` and `updates/Relay.relayupdate` together on the private main branch.
5. Test **Check for updates** from an earlier build on a disposable account, including restart and cleanup. The app reads the stable package on main. A GitHub Releases entry is optional.

Relay is an independent personal utility. Riot Games does not supply or endorse it. Client changes can affect compatibility.
