# Stock UI map: L01.048

This is an observation-based map of the user-supplied L01.048 application running in the pinned DM32 QEMU model.
**The FM/DMR baseline atlas contains 168 observed routes.** Captures cover both the blank radio (`Null Ch.`) and
the validated synthetic fixture: three test channels, three contacts, an RX group list, and two zones.
This is a menu/widget/navigation reference, not certification of every runtime or hardware-dependent state.

- Local gallery: <http://127.0.0.1:8765/references/>
- Machine-readable route evidence: [ui-routes.json](ui-routes.json)
- Full-resolution images and capture sheets: `local/ui-references/` (untracked)

## Confirmed screens and routes

| Screen | Entry | Confirmed behaviour | Local reference |
| --- | --- | --- | --- |
| Standby | Application boot | Two empty channel rows, status icons, date/time, Menu and A/B labels | `local/ui-references/stock-standby.png` |
| Main menu | Menu from standby | Talk Group is initially highlighted; visible entries are listed below | `local/ui-references/stock-menu.png` |
| Main menu, Scan selected | Down from the first menu entry | Selection moves from Talk Group to Scan | `local/ui-references/stock-menu-scan.png` |
| Return to standby | Back from the main menu | The dual-channel standby display returns | `local/ui-references/after-back.png` |
| DMR standby | Down from synthetic FM standby | Active B wraps from channel 1 to channel 3, `TEST DMR B`; A stays on `TEST FM` | `local/ui-references/contacts-v2/01-Down.png` |
| Talk Group | OK on the first main-menu entry, with DMR active | Contact List, New Contact, Manual Dial, CSV Contacts, Talker Alias | `local/ui-references/contacts-v2/03-Ok.png` |
| Contacts | OK on Contact List | `Contacts 1/3`: TEST GROUP A, TEST GROUP B, TEST PRIVATE | `local/ui-references/contacts-v2/04-Ok.png` |
| Zone List | OK on Zone | `Zone List 1/3`: TEST ALL, TEST DIGITAL, Add Zone | `local/ui-references/synthetic-navigation-02/10-Ok.png` |

The first visible menu page contains:

1. Talk Group
2. Scan
3. Zone
4. SMS
5. Call Log
6. Settings
7. GNSS
8. APRS

With the valid DMR fixture active, nine categories are visible: Talk Group, Scan, Zone, SMS, Call Log, Settings,
Roaming, GNSS, and APRS. Up from the first row wraps to APRS. With the valid FM fixture active, only **Scan, Zone,
Settings, and GNSS** are visible (`local/ui-references/fm-channel-confirmed/01-Menu.png`).
The earlier blank-radio capture exposes a different set; it is not a valid FM configuration baseline.
The upstream documentation describes ten categories for DM32.00.01.048; that count and its flash addresses must
not be assumed to apply unchanged to L01.048.

## Input and capture evidence

- Menu, Down, OK, and Back were injected through the real GPIO sequencer; all four sequences completed.
- Scan's initial failed capture was replaced by verified Scan Switch and Scan List captures in the final atlas.
- Captures can briefly show partially repainted screens. Confirm the final screen before adding a reference.
- Sequence duration includes the firmware's scan-read hold/release counts, not milliseconds. Wait for the
  control panel to re-enable the keypad before sending another key.
- The current browser runner, keypad table, and image adapter are documented in the project README.
- Synthetic contact records alone did not populate the stock list. Adding the documented block `0x0B` quick-access
  counts, bitmap, and sorted indexes made all three contacts visible. The input fixture remains unchanged on disk.
- The short-pulse capture walks confirm one-step selection changes and Back navigation through the Talk Group
  hierarchy. They do not establish every long-press behaviour.

## Observed menu inventory

The following labels are transcribed from actual L01.048 captures, not inferred from the upstream decompiler.
The primary evidence is in `local/ui-references/top-level-v2/`, `settings-pages/`, `radio-groups/`,
`radio-leaves-v3/`, `remaining-leaves-v2/`, and `application-leaves-cold/`.

```text
Standby
  Talk Group
    Contact List -> group/private contacts
    New Contact -> Private ID entry
    Manual Dial -> Private ID entry, Option / Del
    CSV Contacts -> no transition with the current fixture
    Talker Alias -> Alias Tx Set / Alias Rx Display
  Scan
    Scan Switch -> ON / OFF
    Scan List -> NONE with this fixture
  Zone -> TEST ALL / TEST DIGITAL / Add Zone
    Zone actions -> Select / Channel List / Add Channel / Edit Name
  SMS
    InBox -> InBox List / Delete All
    New Msg -> 128-character Text editor
    OutBox -> OutBox List / Delete All
    Quick Text -> empty with this fixture
    DraftBox -> DraftBox List / Delete All
  Call Log
    Missed / Answered / Sent -> empty history with this fixture
    Delete
  Settings
    Radio Settings
      Voice Func
        Radio Silent / Battery Low / Key Tone / SMS Prompt / Group Call
        Private Call / Call End / Talk Permit / StartUp Sound / Voice Prompt / Ana Roger
      Key Func
        Key Lock -> Switch / Delay Time
        Press SK1 Short / Press SK1 Long / Press SK2 Short / Press SK2 Long
        Press P1 Short / Press P1 Long / Press P2 Short / Press P2 Long
        Long Press Time
      Display Func
        Back Light / Light Time / Start Display / CallSign Color / CHG Font Color
        CH Color A / CH Color B / Zone Color A / Zone Color B / CH Mode Display
        Dual Watch / Language / Display DIR / LED Indicator / Menu Exit Time / Time Set
      Other Func
        Auto PowerOff / TX Timer / TOT Predict / VOX / VOX Delay / Talk Around
        Ana MIC Gain / Digi MIC Gain / Freq Step / PowerSave / FM Radio / FM Radio Moni
        Weather Alarm / TBST Sel / Tail / SMS Format / PCall Match / GCall Match
    Channel Set (DMR)
      Rx Frequency / Tx Frequency / TX Power / Tx Contact / Color Code / Time Slot
      DMR ID / Channel Type / Double Slot / Channel Name / Rx Group List / New Chan
      Digit Encrypt -> Encrypt Switch / Encrypt List
      APRS Receive
    Channel Set (FM)
      Rx Frequency / Tx Frequency / TX Power / CTC/DCS / Channel Type / Channel Name
      New Chan / Bandwidth / Optional Signal / PTT ID / Rx Squelch Mode
    Device Info
      Device Info -> radio name and identifiers
      VerSions -> DM32.01.L01.048, CPS version field
  Roaming (DMR only)
    One time Roam / Roaming Zone / Auto Roaming
  GNSS
    GNSS On/Off / GNSS Info / Time Zone / Disp Format / GNSS Mode
  APRS
    APRS On/Off / Upload ID / Upload Type / Report Channel / Intervals Set
    APRS Info / Upload Beacon / Delete All
```

Additional nested screens:

| Group | Observed screens/options |
| --- | --- |
| Group contact | View Contact, SendMsg |
| Private contact | View Contact, Edit Contact, Delete, SendMsg, Application |
| Edit Contact | Name, Number, Save (Save was not activated) |
| Private Application | Radio Check, Call Alert, Remote Mon., Radio Disable, Radio Enable, Measure Period (commands were not transmitted) |
| CTC/DCS | Tx, Rx, or RxTx; None, CTCSS, DCS_N, DCS_I; CTCSS frequency and DCS code choice lists |
| Alias transmit | Tx With Alias (ON/OFF), Tx Alias Form (ISO 8bit/Unicode) |
| Alias receive | Contact First, Alias First |
| Time Set | Time, Date, Time Display, Display Format |
| Key Lock | Switch (Manual/Auto), Delay Time |
| VOX | VOX SW (ON/OFF), Gain Level |
| New channel | Analog, Digital, A+D TX A, D+A TX D, AM; channel-name entry |
| Message boxes | List and Delete All; empty with this fixture |
| Delete calls | Missed, Answered, Sent; confirmation dialog |
| Auto Roaming | On/Off and Fixed Time Set |

Ordinary chooser families include ON/OFF, frequency step, power saving, radio power, channel type, bandwidth,
tones, time slot, color code, language, display direction, brightness, display colors, date format, and side-key
assignments. Captures preserve the visible options; not every value combination was selected.

## Editor and navigation contracts

- Ordinary choice lists use OK to select and Back to leave. Capturing a choice list is not evidence that its
  hardware effect works.
- `back_verified` in the route JSON means that Back restored **identical parent pixels**. `false` can mean text
  deletion, return to standby, or resetting a menu cursor; it does not always mean cancellation failed.
  `null` means no child transition was observed and no Back test was performed.
- `transition_observed: null` identifies older runs that did not record that flag. Their Back checks and
  screenshots are retained; the export does not fabricate a transition measurement.
- Numeric settings such as TX Timer, TOT Predict, VOX Delay, Long Press Time, and Menu Exit Time use a bright-green
  inline popup rather than a full screen. This is a separate widget family for the redesign.
- Rx/Tx frequency editors and Channel Name do **not** leave on the first Back: it removes the final input character.
  Back's displayed label can be `BACK` even when its behaviour is deletion. This is a confirmed UX inconsistency.
- Text-entry screens use remaining-character counters and mixed `OK`, `Option`, `BACK`, and `Del` labels.
- A normal QEMU CPU reset retains writes in its virtual data chip. The browser `/reset` endpoint now terminates
  and recreates the guest, reloading the immutable test fixture; editor exploration must use this cold reset.
- Main-menu and subgroup cursors can be remembered. The route mapper checks its parent-menu screenshot before
  visiting a group and resets rather than guessing when a Back route differs.
- No-transition captures (CSV Contacts and Talk Around in the DMR fixture) are recorded as such, not certified
  as successful features.
- The raw framebuffer can be truncated during repaint. Incomplete frames return HTTP 503 and are retried;
  stable full-size PNGs are required before a capture is accepted.

## Coverage boundaries and follow-up verification

The baseline menu inventory and common widget families are mapped. These conditions remain outside the verified
atlas and must not be silently removed by the redesign:

- Live receive/transmit, successful radio-control commands, RF scanning/roaming, and audio. The model has no
  complete RF signal path, and no physical radio was accessed.
- GNSS with a valid live fix, populated APRS history, received SMS, real call history, and external CSV contacts.
- Complete channel/contact creation and save workflows, all error branches, long-press behaviour, and every
  selectable value combination. Editor entry and Back behaviour are captured; this is not exhaustive state testing.
- Vendor bootloader/update-mode UI, real calibration, USB/SDIO behaviour, and authentication. The emulator starts
  the application directly with emulator-only boot adapters.
- Hidden categories controlled by settings/features not present in the current fixtures.

The synthetic fixture deliberately omits settings/calibration/resource pages it does not understand. Large
timer values, missing labels/values, and rendering artifacts are therefore **not evidence of factory defaults
or confirmed stock-firmware defects**. Use the atlas for hierarchy and widget references, and verify production
defaults and pixel fidelity against a real radio before finalizing the redesign.

Keep synthetic test fixtures separate from personal radio data. Emulator-only authentication adapters and the
omitted vendor bootloader are not redesign targets. Preserve useful stock features; redesign only after their
navigation and state prerequisites are recorded.
