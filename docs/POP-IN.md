# Pop-in: what is known

**Status: no definitive fix.** Pop-in means buildings, vegetation, objects, reflections and shadows that appear late,
mostly while driving. Below is what the console logs show, what has been ruled out and the one open research
direction. Nothing here is implemented as a fix.

## What the logs show

Sources: the developer's console sessions of the C8T LTO build (TU8, stock clocks, 2026-12-17) and of the European
C6 build.

- **The game's own streaming budget is the limit.** On TU8 the game keeps its streamed resources under about
  **221.5 MiB**, a limit held by its streaming manager.
  - The streaming heap itself is 272 MiB. When the budget is reached, about 243 MiB of it is in use and about
    28.5 MiB is free; the largest free block is 16 MiB.
  - So the loader stops at the game's budget, before it runs out of heap.
- **The budget fills in about a minute of play.** From then on, new requests wait until the game frees memory.
- **More memory does not remove the waits.** A test with a 16 MiB larger budget (237.5 MiB) filled it in about 90 s,
  and the waits went on.
- **Many SD reads are rereads.** 33-52 % of the bytes read from the SD card were data already read earlier in the
  same session: resources released and then requested again.
- **Reads follow the frame rate.** The game's loader starts its reads once per frame (read in the code). At 15 fps
  it starts half as many reads per second as at 30 fps.

Waits per run, counted from the first time the budget was full:

| Run | Frames waiting for memory per 10 s (median / max) | Rereads, share of SD bytes |
|---|---|---|
| C8T 0-REF | 16 / 222 | 49 % |
| C8T, memory predictor on | 112 / 133 | 41 % |
| C8T, streaming trace profile | 114 / 140 | 44 % |
| C8T, budget +16 MiB | 90 / 136 | 33 % |
| European C6, reference | 127 / 168 | 52 % |

"Waiting for memory" is inferred, not logged by the game. It counts frames in which requests were queued, a read slot
was free and the budget was at least 98 % used. It does not mean that a request found no room.

**How the game makes room.** When room is needed, the game frees memory in stages. The first stages remove only
objects that are off screen; later stages remove more. The European C6 build logs the deepest stage reached in each
frame with requests. Over 4 sessions:

| Stage | What it removes | Frames |
|---|---|---|
| 0 | off-screen objects | 59-68 % |
| 1 | off-screen objects | 1-3 % |
| 2 | a pedestrian or a vehicle | 20-30 % |
| 5 | on-screen entities beyond their radius | 8-11 % |
| 7 (last) | never reached | 0 % |

So every request got room in the end. **On TU8 this behaviour is not fully understood yet.** The C8T build could not
log the stage line: its code words were the European executable's. FRANKENSTEIN v2 logs it in its 0-REF profile
([TESTING.md](TESTING.md), step 2).

The SD read cache (`masseffect_io_ranges_mb = 192` in the release `gta4.toml`) was full in the C8T reference session.
It served 37 % of the reads: 595 MB from memory, against 1,028 MB read from the SD card.

## Ruled out

| Idea | Why not |
|---|---|
| More streaming memory (+16 MiB) | tested on the console: it fills in about 90 s and the waits stay |
| Fragmentation, or a best-fit allocator | the loader stops at the game's budget, not for lack of a large free block |
| Reordering the requests | tested on the European build (ST4/ST5): order matters little, the budget is the limit |
| A larger SD read cache (384 MB) | tested in U52: judged worse ([switch-port/32-u53.md](switch-port/32-u53.md)) |
| P1, extra read starts in slow frames | experimental (C9-POP, FRANKENSTEIN; off by default). It frees no memory, so it cannot fix pop-in on its own; it measures how much the read cadence matters |

## Research direction (not implemented)

In the logs the game makes room when a request needs it. An idea under study is to release memory earlier, in frames
with no pending requests, through the game's own first stage (off-screen objects only), so that room already exists
when the next requests come.

This is only a direction. Nothing is written yet. It first needs the TU8 stage data (FRANKENSTEIN v2 0-REF) and the
streaming trace (profile 1-PT2).

## What will not be done

None of these will be used to hide pop-in:
- removing visible objects early;
- shortening the draw distance;
- lowering the traffic or pedestrian density;
- lowering the graphics quality;
- any other trade-off of the game's fidelity.
