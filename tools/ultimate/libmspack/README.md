# libmspack's LZX decoder, with BigTheftNX-4's change

`lzx.h` and `lzxd.c` are libmspack's LZX decoder with one change. `tools/ultimate/fetch_sdk_thirdparty.ps1` copies
them over the originals in `ultimate/sdk/thirdparty/libmspack/cabextract/mspack/`, the folder the SDK's `mspack`
library is compiled from. The rest of libmspack comes from the same fetch.

## Origin and licence

- **libmspack** by Stuart Caie, https://www.cabextract.org.uk/libmspack/. Version 0.11alpha (its `configure.ac`;
  ChangeLog up to 2023-02-12).
- **Taken from** the Ultimate Base, https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base, at commit
  `d7df33445f480648b2e56c0b6b81603fdcae3ece` (`tools/ultimate/BASE_COMMIT`): files
  `sdk/thirdparty/libmspack/cabextract/mspack/lzx.h` and `lzxd.c`.
- **Licence:** GNU Lesser General Public License, version 2.1, as each file's header says. The licence text is
  `COPYING.LIB` in this folder: libmspack's own file, the same as the Ultimate Base's
  `sdk/thirdparty/libmspack/libmspack/COPYING.LIB`.
- The copyright and licence notices in the files are the original ones.

## The change (2026-12-13, BigTheftNX-4 cycle A3, "LZ3")

The Xbox 360's chunked LZX (the XDK's XMemCompress) has no pad byte after an UNCOMPRESSED block of odd length,
where a CAB stream has one. Without this change 6 of GTA IV's streamed resources fail to decompress and the game
freezes on Alderney's map.

- `lzx.h`: a new field `xdk_no_uncompressed_pad` in `struct lzxd_stream`, with a comment (3 lines added).
- `lzxd.c`: `lzxd_init()` sets the field to 0, so CAB streams decode as before (1 line added). When the field is 1,
  the decoder does not skip a pad byte after an odd-length UNCOMPRESSED block (1 line changed).

Nothing else differs from the Ultimate Base's files. The SDK sets the field for GTA IV's streamed resources
(`ultimate/sdk/src/system/lzx.cpp`, key `lzx_xdk_uncompressed_pad`, on by default).
`ultimate/sdk/src/system/lzxd_fast.c` is a further copy of this `lzxd.c`, with its own change described in its header.

## Files

| File | SHA-256 | Bytes |
|---|---|---|
| `lzx.h` | `436a40aa0014c353555a2ce1990ff47e695ce8dbccd73562eb88e477fe14b2b5` | 10,895 |
| `lzxd.c` | `51ea71f72c66babc13e9c6d2ec0036cfa940a7c9769b4eb420fe3f5ce220b4f2` | 30,866 |
| `COPYING.LIB` | `885a03f54b157961236f46843e79972abfcd6890b6cbb368bc7eca328ff95a12` | 26,934 |

`lzx.h` and `lzxd.c` are byte for byte the files the C8T builds (LTO and PGO) compiled. Their line endings are CRLF,
as in the Ultimate Base's copy.
