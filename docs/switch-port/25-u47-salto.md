# 25. U47 (2026-12-03): la sessione 1 U46 letta, la U46 PGO, e il primo giro di interventi profondi (animazioni lontane, GJK nativa, cattura dei lampeggi)

Etichette: **[SW]** misura sulla console · **[PC]** · **[codice]** letto nel codice · **[stima]** non misurato.
Vincoli di ogni riga: clock standard (CPU 1020, GPU 460,8, memoria 1331,2 MHz), popolazione originale al 100 % (nessuna
riduzione di pedoni, traffico, veicoli), nessuna luce/ombra/riflesso spento, nessuna regressione su audio, gameplay,
stabilità. Baseline confrontabili conservate: U44 F, U45 F (`out/console-runs/u45`), U46 N e la U46 PGO (25.2).

## 25.1 Sessione 1 U46 [SW, `out/console-runs/u46`]

**Addestramento (NRO T, `PGO_TRAINING/logs-U46-addestramento`).** `pgo_training_check.py`: 25,3 minuti, giocato da
24,7, **0 blocchi oltre 1 s**, clock standard in 152 intervalli su 152 → **OK**. Stream `pgo-U46/banjo_pgo_1.stream`
(8,9 MB) unito con `pgo_merge.py --gen-build elf-T`: 574 file `.gcda` in `ultimate/pgo-inplace` (la U45 rinominata
`ultimate/pgo-inplace-u45`, intatta) e copiati in `ultimate/pgo-u46-trn`. Il profilo U45 non è stato usato.

**Lampeggi (NRO N, LTO senza PGO, preset U45, `AVVIO-N-GLITCH/logs-U46-lampeggi`).** In strada, a regime (69 finestre
da 10 s):

| | U46 N (senza PGO) | U45 F (PGO, sessione 2) |
|---|---|---|
| fps | 18,0-19,4, media 18,4 (fasce da 10 s) | 20,5 |
| render thread di Renut, busy a frame | 43-46 ms | 28 ms |
| GPU a frame | 38-40 ms (risoluzione dinamica 540-720) | 33 ms (540) |
| draw a frame | ~2.800 | 2.965 |
| CPU per thread (% di un core) | render di Renut **89,6**, main 59,8, render di GTA IV 58,1, mixer 55,6, 3 task worker 52,9, animazioni 18,5, RageAudio 13,3, XMA 7,3, AudioUpd 4,1, streamer 1,7 | render di Renut ~50, main 68, render di GTA IV 50, mixer 49, task 60, animazioni 23, RageAudio 21 |

- Senza PGO il thread di render di Renut è quasi saturo (89,6 %): è la stessa perdita già vista tra U43 N e F (+30 %
  di fps col PGO). La N **non è una misura della U46**: serve solo per i lampeggi; la misura è la U46 PGO (25.2).
- **LZX nativo (LZ1)**: 4.096 blocchi decodificati insieme al decoder del gioco, **0 differenze**, poi solo nativo
  (`[gta4-lzx] 4096 frames verified, 4096 decoded natively alone`). Streamer 1,7 % di un core in media.
- **Cache shader col predittore (SH46)**: in 14 minuti di gioco 20 compilazioni in gioco (media 2,4 s, nessun draw
  in attesa), 1.922 hit della cache DKSH. Le compilazioni che restano sono varianti nuove della U46 (le liste U45).
- **Depth bias (DB1)**: nessuna riga `[renut] U46 depth bias` in tutto l'avvio, cioè meno di 16 cambi di stato con un
  bias diverso da zero: **GTA IV non usa il polygon offset** (o quasi mai). Le prove a) e b) del LEGGIMI non potevano
  cambiare nulla, ed è coerente con l'esito dell'utente ("i test U46 non hanno risolto"). Il depth bias è escluso come
  leva per i lampeggi.
- Blocchi: un solo arresto di 3,4 s (dump del watchdog verso la fine, tutti i thread fermi e a 0 % di CPU, nessuna
  compilazione in corso: compatibile col menu aperto durante le prove); scatti da 100-400 ms solo nell'ingresso in gioco.
- Texture: nessuna raffica di rilascio (`bindless table three quarters full`) in questo avvio.
- **L'utente**: lampeggi ancora presenti su vetri delle auto, cavi tra i lampioni, cassonetti, insegne illuminate,
  lampioni che si accendono e spengono, piccole ombre a terra, sbalzi di luminosità. Nessuna delle prove a-e li toglie.

## 25.2 La U46 PGO [PC]

`build_switch.bat pgo` con `THEFT4_PGO_DIR=ultimate/pgo-u46-trn`, etichetta `u46`, NRO "Theft4-NX U46 - PGO" (log
`out/u46/build-pgo.log`, ~1 h 35, nessun errore, nessun avviso di profilo mancante). Lo stamp è `a4efeb3ec94d+u46`
(il commit dei documenti U46: il codice è quello di c09fa04). Pacchetto `out/console-runs/u46pgo-base`:

| file | byte | SHA-256 |
|---|---|---|
| `theft4-ultimate.nro` ("Theft4-NX U46 - PGO", `0.7.0-u46`, LTO + PGO U46) | 74.361.029 | `fc05958be3ecf5d3214eec032a319ed0e04bb22713c7cab61c156f4906b67493` |
| `deko3d_shaders.bin` (cache U46, doc 22 §34.4) | 51.485.976 | `5b916622ac2f5625575e2095886c9dc45022688d693f21f5b187465a86fff53d` |

**Baseline U46 verificabile** (prima di ogni modifica U47): commit `c09fa04`/`a4efeb3`, codice generato
`ultimate/app/generated-u46-built` (1.220 file, la generazione U46), profilo `ultimate/pgo-u46-trn`, NRO qui sopra.
La U46 PGO non è ancora stata misurata sulla console: lo fa la sessione U47 (riferimento in un avvio a parte).

## 25.3 Dove va la CPU e cosa si può togliere [SW + codice]

La CPU è satura sui quattro core (338 % su 400 nella U45 F). Il profilo per funzioni più recente resta quello U41
(`out/u41/samples_diag.txt`, piatto); per il renderer e l'audio serve quello del codice U46/U47 (fascia `U47prof` della
sessione U47, 25.5). Con i dati che ci sono:

| leva | dove | quota [SW U41/U45] | intervento U47 | atteso [stima] |
|---|---|---|---|---|
| **C. animazioni dei lontani** | `sub_823EBA98` (main) + `crmtScheduler` (T4 AnimWkr, `sub_8272A568`) | animazioni 18-23 % di un core + l'attesa del main (~13 % del suo tempo) | AN1 (25.4) | −25/−40 % del lavoro delle animazioni nelle strade affollate; 1-3 ms a frame sul main |
| **B. GJK / collisioni** | `sub_8294E390` (GJK) e il suo ciclo di supporto `sub_8290CEA8` | 16 % dei campioni dei task worker (U41), 2 % del main | GJ1 (25.4) | il ciclo dei vertici 2-3× più veloce; 2-4 % dei task worker |
| A. renderer | render di Renut (50 % con PGO), render di GTA IV (50 %) | ~100 % di un core in due | **non in U47**: profilo per funzioni nella sessione U47 (U47prof), poi interventi mirati in U48 | — |
| audio | mixer 49 %, RageAudio 21 %, XMA 7 % | ~81 % di un core | **non in U47** (25.7) | — |

## 25.4 Interventi U47 [codice]

| riga | cosa | chiave (menu Debug) | default | verificato sul PC | rischio |
|---|---|---|---|---|---|
| AN1 | **Animazione adattiva dei lontani**: hook mid-asm all'ingresso di `sub_823EBA98(director, entità, dt)` (`config/renut_hooks.toml`, `cpu/gta4_anim_lod.cpp`). Oltre N metri dalla camera un'entità aggiorna la posa un frame sì e uno no, oltre 2N due su tre; il dt dei frame saltati si somma al successivo (velocità dell'animazione invariata). Nessuna entità tolta, nessun modello cambiato. Camera: `gViewInverse` (costanti VS c12-c15) dei draw del G-buffer (z scritto, viewport 1280x720, due render target), una lettura ogni 32 draw nel thread di render di GTA IV, presa solo se le righe sono versori; posizione dell'entità: matrice a +0x20 (traslazione a +0x30), altrimenti +0x10. **Auto-controllo**: se in 512 chiamate nessuna entità è entro 40 m dalla camera (il giocatore lo è sempre), la camera o la disposizione non sono quelle attese e non si salta nulla | `t4_anim_lod_m` "Distant animation": Off / 30 / 45 / 20 m (live) | Off; 30 m nei preset U47, U47anim, U47trn | compilato; la disposizione e la camera si verificano nel log della console (`[anim-lod]`: le prime 8 entità con posizione e distanza, una riga ogni 10 s) | visivo: animazione a 10 Hz oltre 30 m a 20 fps; possibili pose ferme se il gioco legge le ossa di un'entità saltata nello stesso frame; da guardare nella sessione |
| GJ1 | **GJK nativa, ciclo del supporto**: in ogni forma in esecuzione di `sub_8290CEA8` (copie calde `n_8290CEA8.h` e `n_8294E390.h`) `theft4::gjk::SupportScan` (NEON, `cpu/hot/gta4_gjk_native.h`) guarda quattro vertici a passo (`vld3` dei tre int16 big-endian, la stessa `REX_VMADDFP` fusa, i prodotti e le somme di `rex_dp_ps_` nello stesso ordine, il confronto con le maschere v0/v6 del ciclo, il primo dei pari), poi il ciclo generato continua dal vertice raggiunto e fa sempre l'ultimo (registri finali identici). Inserito da `tools/ultimate/gen_gjk_native.py` dopo `post_codegen` | `t4_gjk_native` "GJK support loop native" (live) | On | **`gjk_support_test`: 200.000 poliedri casuali (pari, maschere delle tre forme), 0 differenze** contro il ciclo scritto vertice per vertice | basso: esatto; una variante del ciclo diversa da quella attesa fa fermare lo script (nessuna patch) |
| DG1 | **Cattura dei lampeggi**: ogni cambio della voce del menu registra, 3 s dopo, tutti i draw di 4 frame consecutivi (con le texture lette dai due shader: parole dei fetch, header, descrittori host; e gli hash delle costanti VS e PS) nel `renut_001.log`; `tools/ultimate/run_analysis/drawlog_flicker.py` allinea i draw dei 4 frame e dice quale cambia e come (pipeline, texture, costanti alternate A-B-A, passate presenti solo in alcuni frame) | `t4_glitch_capture` "Flicker capture (4 frames)": Off / On (live; massimo 8 catture) | Off | analizzatore provato su un log sintetico | nessuno (diagnostica; durante la cattura i draw passano dal percorso completo) |

### 25.4.1 Perché la cattura e non un'altra prova "alla cieca" sui lampeggi

Escluse finora con prove sulla console: clamp 7e3 (R1), barriera dei vertex shader (R3/FL1), resolve saltate (R4),
hand-over della depth (R5), kick submit (KS1), Zcull (FL2), percorso veloce (G1), barriere (G2), skip delle texture (G3),
depth bias (DB1, qui sopra: GTA IV non lo usa), risoluzione ferma, barriera dopo i draw di depth. Ognuna era una causa
possibile; nessuna lo era. Gli oggetti dell'elenco (vetri, cavi, cassonetti, insegne, lampioni, piccole ombre,
luminosità) non hanno un solo shader o un solo passaggio in comune che il log di oggi possa indicare. La cattura dice,
per ogni draw di una scena ferma, **che cosa cambia tra un frame e il successivo**: è la prima prova che individua la
causa invece di confermarne o smentirne una.

Ipotesi restanti, che la cattura distingue:
1. **Stato vecchio nei delta marcati** (`ssasr_renut_host50` #2): un pezzo del device cambiato senza segno (il log U46
   ne ha uno, `+12544 0x3100`, le parole delle texture, poi confrontato a ogni delta). Un draw con le texture di un altro
   → `tx` che cambia a parità di shader.
2. **Varianti di pipeline** che si alternano (generica/specializzata, chiavi sul rapporto di scala della risoluzione
   dinamica) → `pk` che cambia.
3. **Texture rifatte o rilasciate** (descrittore host diverso) → `tx` che cambia col solo indice host.
4. **Lavoro del gioco a frame alterni** (luci, ombre, riflessi aggiornati un frame sì e uno no) → passate o draw presenti
   in metà dei frame: comportamento del gioco, da confrontare col PC.
5. **Precisione della depth dopo il ripristino EDRAM** (il problema documentato da Xenia,
   `depth_float24_convert_in_pixel_shader`): la depth ricaricata a 20e4 contro i frammenti a 32 bit. Il nostro resolve
   tronca (`EncodeFloat20e4`), quindi con i test GREATER_EQUAL della depth invertita di GTA IV il caso dei piani
   coincidenti passa; resta possibile per test LESS o EQUAL: la cattura dà la `dc` (funzione della depth) di ogni draw.
6. **Matematica degli shader** (la regola della Xenos "0 × qualsiasi = 0" che il traduttore non applica a MUL/MAD/DP:
   un inf o un NaN che diventa nero o un'esposizione che salta): non visibile dalla cattura dei draw; se 1-5 non
   spiegano, è la prova successiva (pacchetto shader e cache da rifare).

## 25.5 La sessione U47 [pacchetto]

- **Sessione 1** (una sola NRO nuova, la T di addestramento):
  - avvio 1: addestramento U47 (preset `U47trn`: tutte le novità accese, nessun menu), come la U46;
  - avvio 2 (la stessa T, il suo profilo non si usa): cattura dei lampeggi davanti a un lampione/insegna/vetro e un
    giro a piedi per guardare i pedoni lontani (AN1) con la voce del menu accesa e spenta.
- **Sessione 2** (la U47 PGO): un avvio a fasce, una sola NRO e i preset live `U47off` (= U46: GJ1 e AN1 spenti),
  `U47gjk`, `U47anim`, `U47` (tutto), `U47prof` (tutto + campionatore dello stack: il profilo per funzioni di renderer e
  audio), in ordine A/B/A; la U46 PGO in un secondo avvio come riferimento.

## 25.6 Build e pacchetti

**Rigenerazione U47** (`out/u47/generation-u47.json`, 1.220 file, 37.067 funzioni): l'hook mid-asm cambia le
dimensioni e quindi la ripartizione delle funzioni tra i file; confrontate funzione per funzione con la U46
(`generated-u46-built`), 136 differiscono solo per l'inline tra file (`REX_INL` ↔ `__imp__`) e le dichiarazioni "hot" di
fine file, più `sub_823EBA98` (l'hook) e le due copie della GJK (il blocco GJ1, "1 running form patched" ciascuna).
Test: `run_all` **PASS 12/12** (con `test_gjk_support`), `shift_carry_fctid_test` e `msr_per_thread_test` **PASS**, i
due toml della sessione `config_check` PASS, gli oggetti Switch modificati compilati da soli prima della build.

| file (`out/console-runs/u47`, `COPY_TO_SD/switch/theft4-ultimate/`) | build | byte | SHA-256 |
|---|---|---|---|
| `theft4-ultimate-u47-pgo-training.nro` (T, "Theft4-NX U47 - PGO training", pgogen, commit 04070e4) | `04070e454210+u47trn` | 104.519.877 | `673b0ec9acd7ddcec94525f15e85044d78a98547321e055855948e38785e9e78` |
| `theft4-ultimate-u46-pgo.nro` ("Theft4-NX U46 - PGO", 25.2) | `a4efeb3ec94d+u46` | 74.361.029 | `fc05958be3ecf5d3214eec032a319ed0e04bb22713c7cab61c156f4906b67493` |
| `deko3d_shaders.bin` (la cache della SD a fine sessione U46) | — | 53.225.500 | `384c1ba376c31067…` (SHA256SUMS.txt) |

Nell'ELF di T: `T4AnimLodSchedule`, `theft4::anim_lod::SampleCamera`, `renut::gpu::T4CaptureFrameLocked`,
`theft4::gjk::On`. `SHA256SUMS.txt` ricontrollato file per file (0 differenze). Il LEGGIMI è stato riscritto dopo il
primo assemblaggio (percorso della U46 PGO, "non ancora misurata"); la prima versione è in `u47-draft1`.

**Dopo l'addestramento**: `tools/ultimate/run_packages/u47/finish_u47_pgo.ps1 -Logs <logs> -Pgo <pgo>` (controllo, profilo
U46 rinominato `pgo-inplace-u46`, unione, `pgo-u47-trn`, build "Theft4-NX U47 - PGO", pacchetto). Se il controllo non è
OK il profilo non si usa (né U45 né U46): si prepara una U47 LTO senza PGO, chiaramente nominata, e si rifà
l'addestramento.

**Non verificato sulla console**: nulla della U47. AN1 dipende da due ipotesi sulla disposizione dei dati (camera in
c12-c15, posizione dell'entità a +0x20/+0x30); se non valgono, l'auto-controllo la tiene spenta e il log lo dice.

## 25.7 Audio e renderer: perché non in U47

- **Audio** (~81 % di un core, mixer 49 %): ogni funzione calda del mixer ha già un nativo (routing con il ciclo delle
  voci NEON, riverbero, biquad, limiter, resampler; quelli inesatti col preset U25audio). Le leve rimaste (router nativo
  intero, riverbero a otto pettini in parallelo, wave player in loop silenziosi aggiornati ogni N frame come GTA V NX,
  sganciare il main dall'attesa di AudioUpd) vanno scelte sul profilo per funzioni del codice di oggi (U47prof), non su
  quello U41: l'ultima stima (doc 22 §34.6) dava al router nativo 2-4 % di un core.
- **Confronto con l'altro port di GTA IV** (kabba536, `C:\dev\refs\gta4-kabba536`, istantanea dbd7288 del
  2026-10-19), verificando la base: le sue cifre sono **un solo thread** su un core da 100 %: "the audio thread used
  80-93 % of one core" (profilo in città, prima delle sue native DSP) e "the XAudio2 processing thread, which takes ~85 %
  of a core" (il thread di `0x821909D0` del suo eseguibile, lo stesso ruolo del nostro supervisore `0x82169400`, il
  "mixer"). Sulla **stessa base** il nostro mixer vale **49 %** (U45 F, PGO) e 55,6 % (U46 N senza PGO): circa 35-40 %
  meno del suo. Il nostro "~81 %" è un'altra base: la **somma** di mixer, RageAudio, XMA e AudioUpd; il suo port non
  pubblica quella somma. GTA V NX (README del 2026-12-02) non pubblica percentuali di CPU dell'audio.
- **Renderer nativo** (I14): i due thread di render valgono ~100 % di un core; Renut cattura già al livello D3D (hook
  del device, delta del device, replay su deko3d). Riscriverlo senza il replay è un progetto di settimane; i blocchi da
  togliere si scelgono sul profilo U47prof.
