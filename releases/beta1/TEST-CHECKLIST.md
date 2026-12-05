# Beta 1: checks before publishing

Each line is checked on the console with the exact files of the release (not a rebuild). Note the result and date.

| # | check | how | result |
|---|---|---|---|
| 1 | The beta NRO starts and reaches play | fresh `sdmc:/switch/theft4-ultimate/` with only the release files and `game_root/` | |
| 2 | Forwarder shows the icon and "BigTheftNX-4 Beta 1" | make the forwarder from the NRO with the usual tool | |
| 3 | Stock clocks, 10 min street walk: fps in the expected range (22-27) | `tools/ultimate/raccogli_sessioni.ps1`, riepilogo.txt | |
| 4 | First start without a cache: stutter only while the cache builds, then smooth | delete the cache files, two launches | |
| 5 | Audio: no crackle in normal play | listen 10 min in a crowded street | |
| 6 | Pedestrians and traffic as in the original (density 100 %) | look at a crowded street | |
| 7 | Save and load a game | the game's own save | |
| 8 | Exit through HOME and close: no crash log | `logs/rex/rex_crash.log` absent | |
| 9 | Hashes of the published files match `SHA256SUMS.txt` | `certutil -hashfile <file> SHA256` | |
| 10 | The release contains no game file and no shader cache | list the archive | |

GPL-3.0: the release's source is commit `c52e243d209c` of the development repository; publish the source tree of that
commit (or this repository at the matching tag) together with the binaries.
