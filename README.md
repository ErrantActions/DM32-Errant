# DM32-Errant

Stock-based feature patches for the Baofeng DM-32UV. The patch-development tools and documentation from
[awkaplan/dm32uv-re](https://github.com/awkaplan/dm32uv-re) are our base;
[DM32Mayhem](https://github.com/ErrantActions/DM32Mayhem) is a reference for feature ideas, not the firmware base.

## Layout

- `upstream/tools/`: the original patch builders, safety checks, API headers, templates, and example source.
- `upstream/docs/`: stock-behaviour and patch-development documentation.
- `upstream/tests/`: the original tooling tests.
- `upstream/data/`: allocation and occupied-region safety registries, without firmware.
- Future feature patches belong outside `upstream/`, in this project's `patches/` directory.
- `prototype/`: the separate modern-radio GUI exploration; not firmware and not connected to QEMU.
- `firmware/ui/`: native L01.048 C frontend, licensed fonts, exact hooks and allocation claims.

In our local multi-repository workspace, the preserved Mayhem checkout is in `../mayhem-reference/`, and the
original stock update files remain in `../Stock-Firmware/`. Neither is part of this repository.

## Modern GUI prototype

```powershell
node tools\build-prototype-catalog.mjs
.\tools\run-prototype.ps1
```

Open <http://127.0.0.1:8766>. The radio display is authored at 240x320, enlarged for review, with original SVG
icons and short transitions. System reduced-motion preferences are respected, and animations can also be
disabled in the review panel or Display settings.

Channels/receiver selection, zone filtering, contact details, message composition, draft protection, draft
editing, and simulated outbox sends work in browser memory. Back navigates; * deletes text while editing. Unsaved
messages offer Keep editing, Save draft, or Discard edits. Nothing is persisted across a page reload.

The prototype is **hardware-first**: LCD clicks are disabled by default. The simulated front panel matches the
user-supplied device photo: Menu/OK on the left, shared Home/Back on the right, Up/Down and P1/P2 in the center,
and the numeric keypad below. P1/P2 are left/right, as confirmed by the user. There is no invented center OK or
dedicated Apps button.

| Physical control | Proposed redesign binding | Desktop equivalent |
| --- | --- | --- |
| Menu/OK | Activate the highlighted Home/menu item; finish text editing | Enter or M |
| Home/Back | Short press Back; hold 600 ms Home, preserving dirty-draft confirmation | Escape / Home |
| Up/Down | Move the Home highlight without tuning; grid rows or list items; fields in the composer | Up/Down arrows |
| P1/P2 | Left/right; select A/B respectively on Home; move the text cursor while editing | Left/Right arrows |
| Encoder | Previous/next channel or menu item, without a push action | `[` / `]` |
| 1-9 outside editing | Focus a numbered item; OK confirms | 1-9 |
| 2-9 while editing | Multi-tap letters; a new key or 800 ms commits a character | Number keys |
| 0 / 1 while editing | Space / punctuation; literal digits in numeric mode | 0 / 1 |
| * / # while editing | Delete before cursor / cycle abc, ABC, 123 | * or Backspace / # |
| SK1 / SK2 | Prototype quick channels / scan from Home; assignments remain provisional | F1 / F2 |
| PTT | Explicitly unavailable for RF in this prototype; never sends a message | P |

Home focus cycles through the active channel, standby receiver (when visible), zone, and Apps. OK activates
that target; only the encoder changes the channel directly on Home. Number shortcuts can also open Apps.
Menu/OK on the highlighted active channel opens **that channel's settings**, not the channel list.
Selecting a receiver with P1/P2 or activating the standby card moves focus to the new active channel.
Name, receive/transmit frequency, power, mode, and the relevant DMR slot/color code or FM bandwidth can be
edited in a local draft. OK accepts a field; Back cancels a field. Save changes applies the draft to prototype
memory only. Leaving modified settings offers Keep editing, Save changes, or Discard edits.
Frequency editors use numeric keys, `#` for a decimal point, `*` to delete, and P1/P2 to move the cursor.
RF band limits and actual radio writes are not implemented by this browser prototype. The channel list remains
under Apps -> Channels.

Select the message field and press OK to enter keypad-editing mode. P1/P2 move the insertion point; Up/Down
leave editing and move between fields. Press OK to finish editing, then Down and OK to save a draft.
The text field is read-only to the browser: no touchscreen or full desktop keyboard is required.
An inspection-only checkbox can re-enable LCD clicks, but it is not part of the hardware workflow.

These are prototype software bindings, not claims about stock key assignments or confirmed pin wiring.
The source board input map supports the keypad/side-key/encoder families; some physical labels and extra
programmable-key wiring remain unverified. The analog volume knob is not used for digital UI navigation.

The stock feature library is generated from the observed UI map and retains all 168 mapped routes. Controls
not implemented in this first prototype are explicitly labeled **reference-only**, not successful simulations.
The scan and receiving scenarios are visual previews; no RF, real message delivery, location request, QEMU
control, firmware write, or external service is used. Stock continues separately on port 8765.

Run the workflow tests with `npm test --prefix prototype`. No package installation is required.
This remains the design reference. The native firmware integration has separate build and verification commands below.

## Upstream provenance and licensing

This is a **source-only derivative, not a full GitHub fork**. The imported snapshot is from
commit [`024a0a9ad269f725d24534d355b0f5c975ddb292`](https://github.com/awkaplan/dm32uv-re/commit/024a0a9ad269f725d24534d355b0f5c975ddb292).
Imported files retain their upstream content and notices.

Required Notice: Copyright 2026 Alex Kaplan (https://github.com/awkaplan/dm32uv-re)

The project uses the [PolyForm Noncommercial License 1.0.0](LICENSE.md). See
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) for separately licensed material. Mayhem retains its own license
in its separate repository.

Excluded from this snapshot:

- Vendor firmware, patched firmware sectors, extracted assets, and live radio captures.
- The reconstructed vendor corpus (`src/`, `include/`, `meta/`, `site/`, `build/` at the upstream root).
- Recorded emulator runs, machine-local dependency locks, and third-party submodules.

The preserved upstream documentation describes the complete upstream checkout. Its references to omitted files,
Docker environments, generated metadata, and firmware are not promises that those inputs are available here.

## Checks that run without a radio or firmware

From `upstream/tests/`, with Python 3.12 or newer:

```text
python -B -m unittest -v test_extra_allocations test_safety_gates.BuildPatchRefusesPerUnitSector test_lint_manifest.Pattern12Counters
```

These focused upstream tests exercise allocation collision checks, protected-sector refusal, and branch-count
validation using synthetic inputs. The complete upstream suite also needs excluded corpus data, firmware,
specifications, and/or a C-SKY toolchain and custom QEMU.

## Before building a feature

Read `upstream/docs/menu-system.md`, `upstream/docs/keypad-input.md`,
`upstream/docs/rtos-and-memory.md`, `upstream/docs/patch-patterns.md`, and `upstream/CLAUDE.md`.
Use the existing out-of-tree patch workflow described in `upstream/tools/README.md`; do not modify the imported
snapshot just to add a feature.

### Complete UI rewrite: implementation boundary

The replacement under `firmware/ui/rewrite/` is a **new native UI layer**, not another stock-rendering
patch. Its completion requirement is all 168 mapped routes functional, retaining radio/RTOS services
but with no stock menu, editor or navigation fallbacks.

The new core currently implements native keypad editing, fixed-point numeric validation, choice drafts,
navigation history, dirty-exit confirmation, asynchronous/failed-save preservation and short Back/held Home
input handling. The route inventory is generated from the observed map and rejects missing or duplicate
entries. Activation requires a binding for every route; weak success-shaped service defaults are not used.

The standalone screen controller handles native lists/grids, empty states, field staging, action
confirmation and pending operations. Home arrows select without tuning; P1/P2 select the receiver,
and the encoder tunes only on Home. Held Home protects unfinished field edits, including failed saves.
Page descriptions and rows must be synchronous, side-effect-free reads. Opening an action page never
executes its service: OK does. Staging edits must not persist them; commit/discard own the transaction,
and a failed operation must leave the draft intact. These contracts currently have host test backends,
not verified L01 radio-service bindings.

The native widget renderer now draws RGB565 Home cards, lists/grids, choice/current-value markers,
keypad text/numeric editors, dirty-exit dialogs, pending/error states, empty lists and information pages.
It shares the existing dithered gradients, raised panels and font rasterization with the hybrid frontend,
uses one 480-byte LCD row rather than a framebuffer, and stops explicitly on an LCD write failure.
Controller tests exercise the renderer with synthetic service data; this does not certify radio bindings.

The first exact L01 storage bindings are now verified by executing the native C channel backend inside
QEMU, without entering a stock editor. It stages whole 48-byte channel records, preserves unrelated flags,
checks write readback, protects conflicting/unconfirmed saves, and uses the stock copy-on-write service.
FM name/RX/power/bandwidth and DMR power/slot/color survive a cold boot; staged Cancel does not persist.
Active-channel lookup and live reload are also checked: the native backend enters the stock RF tuning
routine with the saved settings and rejects attempts to apply an unrelated channel.
Native Back Light, Light Time, Key Tone, SMS Prompt, Group/Private Call, Call End and Talk Permit services
now also verify persisted values and runtime caches, including preservation of neighboring packed flags.
Back Light enforces the six actual menu choices and reaches the hardware PWM driver with the requested
duty; cache changes alone are not counted as a working brightness control. Stock menu redraw routines
are not used by these service adapters.
The channel mapper points 16 bytes past each record's start, and later banks do not share the first bank's
header layout. The backend uses that stock mapper rather than guessing offsets.

This is **service verification in QEMU, not complete route or physical RF certification**. RF band validation,
serialized mutation ownership (including CPS), contacts/messages/settings/scan/GNSS services, and complete
input/rendering ownership remain unfinished. The separate `l01-channel-probe` image is an emulator test
entry with no UI hooks, not a deployable replacement UI. The running hybrid viewer is unchanged.
The route descriptor collector follows the recorded cold-boot paths and records stock widget metadata.
Its results are explicitly research-only; collecting a descriptor never marks that route functional.
Capture version 2 uses a clean boot without a synthetic wake key and waits for key processing to settle.
Earlier captures could stop at parent menus and must not be used as verified field bindings.
Capture version 3 additionally waits for the actual initialized FM Home record and screen mode instead
of assuming a fixed boot delay is enough. Failed startup records are reported, not treated as valid routes.

This core is **not yet integrated into the running firmware**. Stock-service bindings, route-specific
widgets and end-to-end migration remain required. Passing the core tests or generating 168 labels does not
mean the rewrite is complete. The current QEMU viewer remains the separately documented hybrid build.

```powershell
node tools\build-ui-rewrite-catalog.mjs --check
wsl.exe -d K2DebianKernelBuilder --cd $PWD -- sh -lc 'gcc -std=c11 -Wall -Wextra -Werror firmware/ui/rewrite/ui_core.c firmware/ui/rewrite/ui_input.c firmware/ui/rewrite/ui_routes.c firmware/ui/rewrite/ui_core_test.c -o local/ui-rewrite/core-tests && local/ui-rewrite/core-tests'
wsl.exe -d K2DebianKernelBuilder --cd $PWD -- sh -lc 'gcc -std=c11 -Wall -Wextra -Werror firmware/ui/rewrite/ui_core.c firmware/ui/rewrite/ui_input.c firmware/ui/rewrite/ui_routes.c firmware/ui/rewrite/ui_controller.c firmware/ui/rewrite/ui_render.c firmware/ui/vendor/radiofoundry/fonts.c firmware/ui/rewrite/ui_controller_test.c -o local/ui-rewrite/controller-tests && local/ui-rewrite/controller-tests'
wsl.exe -d K2DebianKernelBuilder --cd $PWD -- sh -lc 'gcc -std=c11 -Wall -Wextra -Werror firmware/ui/rewrite/ui_channel.c firmware/ui/rewrite/ui_channel_test.c -o local/ui-rewrite/channel-tests && local/ui-rewrite/channel-tests'
```

With the existing C-SKY toolchain environment configured, run `tools\verify_l01_storage.py --native-backend`
inside WSL with `--firmware` pointing at the pinned stock updater and `--qemu` at the pinned emulator binary.
It builds the probe through the allocation-checked manifest builder and uses isolated guests and output copies.

### Native firmware UI: first QEMU integration

The native C frontend now builds into the actual stock L01.048 application and renders inside QEMU.
It is **a first integration build, not the completed whole-UI redesign or a flashable release**.
Home, the app grid, Tools and the channel-settings selector use the new graphics. Names/frequencies come
from real stock channel snapshots; the original status strip and radio tasks remain in place.
The native skin uses dithered RGB565 gradients, raised cards with shadows/highlights, color-coded icon badges
and a stronger frequency hierarchy. Decorative contours are artwork, not simulated RF activity.
The late stock receiver-mode bitmap is suppressed only while the native Home shell owns the display;
stock screens retain their original renderer, preventing a cyan legacy badge from overpainting the new cards.
The periodic stock date/time painter is also gated on native screens. RTC reading and cache updates still
run; only its legacy formatting/drawing is skipped, so clock ticks cannot paint green text over native fields.
Up/Down selects on Home without tuning. P1/P2 selects real A/B receivers idempotently.
Menu/OK on the active channel opens that channel's settings.

```powershell
.\tools\build-native-ui.ps1
.\tools\verify-native-ui.ps1
.\tools\run-native-ui.ps1
```

Open <http://127.0.0.1:8768>. This LCD is compiled firmware output, not the prototype on 8766.
The physical-style review controls have one Menu/OK and one Home/Back button, arrows/P1/P2 and the keypad;
the LCD itself is not clickable. The stock viewer on 8765 is unchanged.
Stop the launch terminal with Ctrl+C, or POST to `/shutdown` on 8768. `-Port` can select another unused port.

**FM TX Power** now uses a native choice screen with the stock controller underneath: the current setting and
cursor are distinct, P1/P2 or Up/Down navigates, OK applies real High/Low/Mid power, and Back cancels.
DMR TX Power is explicitly left stock until its entry path is verified.
The original stock save/cancel navigation is retained; Back through its parent menus returns to the native
channel-settings selector. This does not simulate radio writes.
The active card reads the stock selected-channel working record, so applied runtime settings are not
hidden by stale A/B snapshot caches. This is not a claim of persistence across a cold reset.
Known pre-existing limitation: the legacy-editor navigation macro can fail after returning through other
stock editors. This also reproduces on the previous live image; cold reset restores entry. Power value
checks use isolated cold boots rather than claiming that legacy re-entry is fixed by this graphics change.

The remaining settings fields and applications **bridge into stock editors and menus**. Stock save/cancel
rules apply there; Back through those menus returns to the native selector. This does not implement the
prototype's protected drafts, custom multi-tap editor or held-Home behavior yet. Apps -> Channel setup opens
the existing channel-settings menu, not a new channel browser. Contacts, Messages and Tools require DMR;
unsupported FM selections show a notification. Non-ASCII names are explicitly labeled unsupported rather
than silently transliterated. Encoder pin wiring, native encoder routing and animations remain unverified
or unported.

The isolated verifier checks visible LCD focus, no channel tuning from Home arrows, real receiver selection,
the app grid (including Messages availability), preserved Home focus, direct settings and a real
frequency-editor round trip in FM and DMR. TX Power checks cover all three real values, cancellation,
and the retained stock navigation back to native settings. A local DMR-first variant swaps two synthetic channel records
and their routing entries and adjusts digital-zone membership; it does not alter the original fixture.
The verifier checks LCD/keypad mux ownership and
the unchanged synthetic data-chip input. Screenshots and hash-bound results stay in
`local/native-ui/verification/`; generated vendor-containing images are never published.

The native build prerequisites are installed in the existing WSL distro. The compiler is the project's
official pinned compiler-only image, `ghcr.io/radiofoundry/rfoundry-csky-gcc14:20261011b`
(GCC 14.2.0 / binutils 2.43.1), extracted locally to
`\\wsl.localhost\K2DebianKernelBuilder\root\dm32-errant-build\opt\csky-elf`.
It contains no radio firmware.

`tools/csky-build.sh` implements the upstream builder's `--cskybuild` wrapper contract. Set `CSKY_GCC_DIR`
to that toolchain's `bin` directory (using `WSLENV` with `/p` when passing a Windows path). It translates the
builder's `csky-abiv2-elf-*` executable names to this compiler's `csky-elf-*` names; the builder still supplies
`-mcpu=ck803s`.

Do not use the upstream API header as an L01.048 integration profile. It explicitly targets DM32.00.01.048.
For example, its fill-rectangle address `0x03017c50` falls inside another function in the user-supplied L01 image;
L01's fill primitive was identified at `0x03016ff0`, and its keypad scan at `0x03012c58`.
The native profile instead pins the exact original updater SHA256
`fda860febfcf1a234eed7fa73272112891074aac83746e4f8dfe224a2a700f8f`.
It uses expected-byte-checked scan/post-call hooks and the Home refresh epilogue, including partial refreshes.
The renderer holds the stock LCD semaphore, streams one 480-byte RGB565 row, issues RAM-write explicitly
after setting each window, and leaves the stock bus restore in place.
The build uses the unchanged upstream safety gates: exact base hash, declared placements, branch round trips,
erased bytes in the generated emulator image, and no initialized RAM `.data`.

The spare SRAM/flash claims are **provisional for this emulator input**; updater padding does not prove
physical flash is erased. Boot adapters alter the generated image's synthetic binding sector and initialized
ALPU path solely for emulation. The UI patch builder never writes that sector. No original firmware, real
per-unit sector or physical radio has been modified. **Never flash this build or its sector outputs.**

## Run the stock UI locally

The supplied L01.048 updater **does contain its application's initialized RAM image**. Unlike the upstream's
DM32.00.01.048 flash-dump layout, its 256-byte BFUV32-V2 header must be removed and its payload loaded at
`0x0300c000`. `tools/stock_image.py` checks the boot signature, literal-pool layout, and RAM-source bounds before
constructing an emulator image. It does not invent missing runtime bytes.

On this Windows workspace, using the existing WSL distro:

```powershell
.\tools\build-stock-qemu.ps1
.\tools\run-stock.ps1
```

Open <http://localhost:8765>. The live LCD and keypad drive the real stock application through QEMU's GPIO key
sequencer, not a recreated UI. Use Menu, Up/Down, OK, Back, and the numeric keys. Enter maps to OK, Escape to Back,
and M to Menu. Wait for a key to finish before pressing the next one. Save PNG downloads directly from the panel.
Stop the launch terminal with Ctrl+C.
For an agent-started background instance, stop it with
`Invoke-RestMethod http://127.0.0.1:8765/shutdown -Method Post` before launching another instance.

`run-stock.ps1 -Firmware <path>` accepts another copy of the supported updater, including the supplied GPS fix,
only if its boot layout and patch-site bytes pass validation. The scripts accept `-WslDistro` and `-EmulatorRoot`
for a different installation. Generated firmware, guest logs, and framebuffer output stay under ignored `local/`.

The build pins the user-selected DM32 board commit `6c1cbe1e497a2ce3fc5e1de5f9af5c4a17df4626`, QEMU
`022aa313628fd74154d21de13d7bd66db46c044e`, and C-SKY overlay `74ec08fbc9f894fc43e766cdafc0d3483dbe54e5`.
WSL needs a C/C++ build environment, Python 3, Ninja, GLib/Pixman/libfdt development headers, Flex, and Bison.
These dependencies are installed locally; the build script does not change system packages.

The emulator starts the application directly, **not the vendor bootloader**. Its generated image has an opt-in,
byte-checked bypass of the unavailable ALPU chip at IRAM `0x16c46`, and a synthetic hardware-binding record matching
the upstream model. The originals are not modified. **Never flash generated images or stage these boot adapters
for a radio.** This environment tests UI/application behaviour, not real RF, audio, authentication, or bootloader
behaviour. Without a codeplug, the standby screen correctly shows `Null Ch.`.

Run the new image/control tests under WSL (the QMP controller uses Unix sockets):

```powershell
wsl -d K2DebianKernelBuilder --cd C:\Code\ErrantRF\base -- python3 -B -m unittest discover -s tests -v
```

## Synthetic test codeplug and UI captures

The generator uses the preserved RadioFoundry stock-format/frequency helpers and the documented contact-index
block. It produces three test channels (FM, DMR slot 1, DMR slot 2), three contacts (two group, one private),
one RX group list, two zones, and a synthetic radio ID. It includes no factory calibration or personal data.
Unknown record fields use the test fixture's zero fill; this is not a factory backup or a physical-radio profile.

```powershell
node --test tests\stock_fixture.test.mjs
node tools\stock_fixture.mjs local\fixtures\my-ui-test.bin
.\tools\run-stock.ps1 -DataFlash .\local\fixtures\my-ui-test.bin
```

The generator refuses to overwrite an existing file. Data-chip inputs are read-only: guest edits affect only
the emulated chip in memory, and no write-back file is enabled. Without `-DataFlash`, the original blank-radio
behaviour is preserved. The currently running local instance uses `local/fixtures/synthetic-datachip-v2.bin`.

Capture a reproducible keypad walk from standby:

```powershell
.\tools\capture-stock.ps1 -Keys @('Down', 'Menu', 'Ok', 'Ok')
```

The helper waits for key completion and a stable PNG, validates the 720x960 output shape, and saves action-named
images plus a JSON capture log under ignored `local/ui-references/`. Do not press browser keys during a scripted
capture. Image names record actions, not assumed screen identities; inspect the final screen before adding it
to [the UI map](docs/UI-MAP.md).

The interactive bridge now uses 20 held scan reads and 10 released reads per click, rather than the upstream
batch scripts' long settling gaps. These are firmware scan reads, not milliseconds. Menu, Up/Down, OK, and Back
were verified with this pacing, including DMR channel selection, the populated Contacts list, and the Zone list.

## Reference atlas and repeatable mapping

Open <http://127.0.0.1:8765/references/> for the local stock screenshot atlas. This is a reference gallery, not
the redesigned UI. Screenshots remain local and untracked; [UI-MAP.md](docs/UI-MAP.md) and
`docs/ui-routes.json` record observed labels, routes, widget types, and coverage boundaries.

`tools/map_stock.py` walks menu groups described by a JSON plan. Each group supplies an `id`, `mode` (`fm` or
`dmr`), an `enter` key sequence from standby, a reference PNG of its initial menu, and the ordered `items`.
The tool checks the menu screenshot before visiting children, captures each child, and checks Back's result.
If Back deletes text or exits to a different screen, it records that result and performs a cold reset before
resuming. It does not treat a non-transition as a verified Back route. Mapping runs require exclusive control
of the emulator keypad.

The browser's **Cold reset** button restarts QEMU and reloads the immutable data-chip input, discarding guest
edits. It is not merely a CPU reset. No reset writes to a physical radio or to the input fixture.

To export accepted mapping runs into route metadata and a local gallery:

```powershell
python tools\export_ui_map.py <run-directory> ... --firmware <updater.bin> --fixture <datachip.bin> --metadata docs\ui-routes.json --gallery local\ui-references\index.html
```

`tools/ui_sheet.py <capture-directory> --out <sheet.png>` builds labeled contact sheets (requires Pillow).
The atlas also links the full-resolution PNGs. Opening a choice/editor does not certify the hardware effect
of changing its value; RF, live GNSS fixes, received calls, and USB/bootloader operations need separate tests.

The exported metadata also contains the reusable group-walk plan:

```powershell
python tools\map_stock.py docs\ui-routes.json --out local\ui-references\new-regression-run
```

This uses the local golden parent-menu PNGs. A source-only clone must first capture its own references using
authorized firmware and synthetic data; the repository intentionally does not ship those vendor-rendered images.
Parent-layout changes must be reviewed before updating the golden references for the redesigned UI.

Nothing in this project should automatically flash a radio. Verify expected bytes and memory claims before
every patch write. Never overwrite the per-unit sector at `0x0300b000`, and never stage emulator-only boot
patches for real hardware. Keep firmware, captures, calibration, identifiers, and generated images out of git.
