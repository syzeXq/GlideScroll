[**English**](README.md) · [Українська](README.uk.md) · [Русский](README.ru.md)

# Glide Scroll

**Glide Scroll is a free, open-source alternative to SmoothScroll for Windows 10 and 11 (x64), built with AI assistance.** This independent project is unaffiliated with SmoothScroll.

[**Download Glide Scroll 2.6 for Windows x64 (ZIP)**](https://raw.githubusercontent.com/syzeXq/GlideScroll/refs/tags/v2.6/downloads/GlideScroll-2.6-Windows-x64.zip) · [Releases](https://github.com/syzeXq/GlideScroll/releases) · [SHA-256](https://github.com/syzeXq/GlideScroll/blob/v2.6/SHA256SUMS)

Turn mouse wheel clicks into smooth motion. Choose how far each click moves, how long it takes and which apps should keep their own scrolling. No subscription, account or installer required.

![Scrolling settings and wheel test in Glide Scroll](docs/scroll.png)

## Get started

1. Exit any older version from the system tray. Extract the entire ZIP to a folder you can write to.
2. Run **Glide.exe** as a regular user. The executable is unsigned. To verify the download, compare the result of `Get-FileHash .\GlideScroll-2.6-Windows-x64.zip` in PowerShell with [SHA256SUMS](https://github.com/syzeXq/GlideScroll/blob/v2.6/SHA256SUMS).
3. Try **Scrolling → Wheel test**. Start with **3 lines**, **420 ms** and **Auto**. Choose **170 ms** for a quicker stop or **720 ms** for a longer glide.
4. Open **Appearance → Language** for English, Українська or Русский. You can also choose a system, light or dark theme and one of five accent colors.

Closing the window leaves Glide in the system tray. Left-click the icon to pause or resume. Right-click it to reopen settings or exit.

## Start with Windows

Turn on **Start at login** in the lower left of the window or in the tray menu. It is off by default. At your next Windows sign-in, Glide starts in the tray with scrolling enabled. Run `Glide.exe` again to open settings.

This applies only to your Windows account. No administrator rights are needed. In-place updates keep the setting. Before moving or deleting Glide, turn it off. After moving, turn it back on from the new folder. If Windows blocks startup, check **Settings → Apps → Startup**.

## Tune scrolling

| If you notice… | Try this |
| --- | --- |
| Long pages fly by too quickly | Disable **Acceleration** or reduce **Lines per step**. |
| Uneven motion on a high-refresh display | Compare **Auto** with your monitor’s actual rate, such as 180 or 240 Hz. This sets the input rate. Each app controls its own rendering. |
| A program skips small movements | Try **Compatibility → One line in Windows**, then **Whole steps only**. The one-line setting affects all apps, including exclusions, until you pause or exit. |
| An app already scrolls smoothly | In **Exclusions**, use **+ Open windows → Add** or **Choose .exe**. The rule applies to every copy with that filename. **Remove** restores Glide. |

Some apps round wheel input to whole lines. Elevated windows may ignore it. Ctrl, Alt, Shift and Windows key combinations pass through unchanged.

<details>
<summary>Exclusions, themes and updates</summary>

![Exclusions by executable name](docs/exceptions.png)
![Theme and language selector](docs/themes.png)
![Update settings](docs/updates.png)

</details>

## Optional Chrome and Edge extension

Open `chrome://extensions` or `edge://extensions`, enable **Developer mode**, click **Load unpacked** and select the extracted `Glide-Web` folder. Reload existing tabs. The extension runs locally on HTTP and HTTPS pages, including frames. It uses its own 430 ms animation.

If you use both tools, exclude `chrome.exe` or `msedge.exe` in Glide to prevent double smoothing. To turn smoothing off completely in the browser, also disable the extension and reload the tabs.

## Updates and privacy

**Upgrading from 2.4?** Install the ZIP once. No GitHub token is needed. If you created one for Glide, [revoke it](https://github.com/settings/personal-access-tokens) and remove `GlideScroll:github.com/syzeXq/GlideScroll` from Windows Credential Manager. Version 2.6 ignores that credential.

- Automatic checks are on by default at startup and every 12 hours. Toggle them in **Updates** or choose **Check and install**. Restart Glide to use a new version. Only `Glide.exe` is replaced. Update the extension separately.
- Checks contact `raw.githubusercontent.com` over HTTPS. Glide verifies the file size, executable format and SHA-256 against the repository manifest. This requires trust in the repository. There is no separate signature.
- Settings and exclusions stay in `HKCU\Software\GlideScroll`. Glide sends no usage analytics, window names or scrolling history.
- To roll back, turn off automatic updates, exit Glide, rename the current executable and rename the desired `Glide.exe.v*.bak` to `Glide.exe`.

## Development

[Build, test and publish](docs/releasing.md) · [Report an issue](https://github.com/syzeXq/GlideScroll/issues) · [CC0 1.0](LICENSE)

For a scrolling issue, include the Windows version, app name, monitor refresh rate and Glide settings. Keep private data out of screenshots.
