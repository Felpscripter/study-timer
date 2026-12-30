# Data map — Study Timer

All data below is created by the user, stored only on the user's device,
never transmitted by the app, and deletable by the user at any time.

| Data | Purpose | Where | Retention |
| --- | --- | --- | --- |
| Theme, language, window/mini position | Restore the app as left | State file | Until user deletes the folder |
| Stopwatch/timer/Pomodoro state and markers | Keep counting across restarts | State file | Until reset or folder deletion |
| Session names, times per day, start counts | Study history, ranking, chart | State file | Until the session type is deleted in the app, or folder deletion |
| Custom alarm sound (copy) and original file name | Play the chosen alarm | App data folder | Until replaced or folder deletion |
| Built-in alarm WAV cache (Linux) | Play built-in melodies | Cache folder | Regenerated; safe to delete |
| KWin keep-above rule (Linux/KDE mini mode) | Keep mini window on top | `~/.config/kwinrulesrc` | Removed when leaving mini mode |
| Clipboard text (copy time / paste session name) | User-initiated copy and paste | System clipboard | Controlled by the user/OS |
| CSV export | User-initiated export of sessions | File chosen by the user | Controlled by the user |

Locations: Windows `%APPDATA%\StudyTimer\estado.txt`,
Linux `~/.config/study-timer/state.txt`.

## Flows

- No inbound collection, no outbound transmission, no sharing.
- One user-initiated external link: footer `@Felpscripter` opens
  `https://github.com/Felpscripter` in the browser. No app data is
  attached to that navigation.
- File dialogs (custom alarm, CSV export) are user-initiated and local.

## Categories

- No identification, contact, credential, financial, location or
  sensitive data (LGPD Art. 5, II) is requested or processed.
- Session names are free text chosen by the user; the app does not
  require or encourage personal data in them.
- No children-specific processing, profiling or targeted content.
