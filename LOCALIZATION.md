# In-game language support

Core dev.19 uses the same 13 interface languages as Damage Meter. Latin American Spanish shares the Spanish menu and selects the Latin American game text. The worker reads the Steam library manifest at startup and checks the initialized Steam API for the current game language. Windows locale and English provide the final fallbacks. An optional Language setting in the [ui] section of core.ini uses the meter language codes. The default is auto.

Monster Info supplies a bounded English identifier in the panel ABI. Core resolves that identifier and the Crown Tracker species ID to the same localized catalog at draw time. Unrecognized third-party labels retain their supplied text. Buff Tracker supplies effect IDs. The timer panel resolves those IDs to localized game item names. A language revision invalidates the HUD raster and refreshes the DirectWrite formats. Long labels fit their existing bounds, and Arabic formats use right-to-left reading direction.

## Sources

- Steam language selection, aliases and selected UI terms derive from Iceborn Damage Meter (MIT). The Core includes its license notice.
- Monster names come from the installed build 421810 common/text/em_names GMDs. The catalog matches each supported Monster Info label to the unique English game string, then selects the corresponding entry in each localized resource. Numeric species IDs alone are insufficient to index the text table.
- Might Seed, Rocksteady Mantle and Temporal Mantle come from the localized item GMDs. Game strings are copyright CAPCOM, separate from the project code license. The training-pole label is supplied by the suite. Raw game resources and extraction tools are not included.
- Core menu and guidance translations are project text. The suite-development meter supplies Spanish option identifiers; the Core localizes those identifiers when drawing its shared menu.

Dev.20 resolves all 20 specialized tool types, the extended consumables,
and the 81 additional status IDs in every supported locale. The data comes
from the installed World item, music_skill, skill_pt, skill, catSkill,
gmk_names and cm_status tables. The expanded timer catalog is ordered by the
dev.2 status IDs. Localized game strings are copyright CAPCOM.

## Verification

The render_dx11.exe --locales test checks the language map, Steam language precedence, timer lookup and matching health/crown labels, including Great Jagras / Gran Jagras. The graphics fixture accepts ICEBORN_TEST_LOCALE to exercise each locale without altering game settings.
