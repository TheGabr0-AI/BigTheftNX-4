# 24. Preparazione della U46 (2026-12-02): il sync con la base fino al port 512, il predittore delle varianti shader, l'audit di GTA V NX, l'inventario delle ottimizzazioni ancora possibili

Etichette: **[SW]** misura sulla console · **[PC]** · **[codice]** letto nel codice · **[stima]** non misurato.
Vincoli che valgono per ogni riga: clock standard (CPU 1020, GPU 460,8, memoria 1331,2 MHz), popolazione originale al
100 % (nessuna riduzione di pedoni, traffico, veicoli), nessuna regressione su audio, grafica, gameplay, stabilità.
Punto di partenza misurato [SW, U44 s2, doc 22 §32]: U44 F ~20 fps in strada, frame ~49 ms, **CPU satura su tutti e
quattro i core** (94/94/94/99,7 %), GPU ~33 ms a 540 righe. Diagnostica in overclock (doc 22 §33.6, non un benchmark):
con la CPU a 1785 MHz la stessa scena fa 31-33 fps con la GPU a ~30 ms. **Per i 30 fps a clock standard bisogna togliere
~40 % del lavoro CPU di un frame**; la GPU diventa il limite solo sotto ~33 ms di CPU.

## 24.1 Il sync con la base di ChanseyIsTheBest

`renut_nx_ultimate_base`: la nostra base è **3c2c86b3 (port 460)**; l'ultimo commit è **e2bded0c (2026-12-02, ports
511-512)**: 12 commit, **52 port (461-512)**, 129 file, +12.871 / −397 righe. Clone di riferimento aggiornato in
`C:\dev\refs\renut_nx_ultimate_base` (`git fetch`, nessun cambio alla nostra repository).

Decisione per ogni port. "Default" = quello della base; lo teniamo salvo motivo scritto qui.

| Port | Cosa | Default base | Per GTA IV | Decisione |
|---|---|---|---|---|
| 461 | ssasr: costi degli shader lotto 1 (parole di conversione dei fetch 8-15, codice di scala, round trip del passo texel a scala 1, origine pixel, fetch legati dei vertex shader come costanti), lista pipeline **versione 9** | on, esatto | meno ALU negli shader; **più varianti** (più costanti di specializzazione → più compilazioni se la cache non le ha) | **integrare**, default; cache offline rifatta (24.3) |
| 462 | resolve solo del rettangolo cambiato; scan-out dalle righe del target; UI depth parziale | on / on / off | GTA IV fa molti resolve: meno banda | **integrare**, default |
| 463 | `XMASetLoopData` esatto (12 byte, campi del loop) | on | GTA IV usa XMA in loop (radio, ambiente) | **integrare** (correttezza audio) |
| 464 | codegen: `vpkd3d128` tipi 3-5 con destinazione = sorgente | on | correttezza; **cambia il codice generato** | **integrare** (vedi 24.2: PGO) |
| 465 | clear con depth più piccolo del colore, un target per volta | on | Vulkan; innocuo su deko3d | **integrare** |
| 466 | hand-over del colore e resolve disegnati blindati (quarantena, seed della destinazione) | on | i nostri glitch di vetri e insegne potrebbero venire da resolve persi: da guardare con le foto | **integrare**, default |
| 467 | codegen: `srad`/`sraw` carry, `fctid` a 2^63 | on | correttezza; cambia il codice generato | **integrare** |
| 468 | uno stub avvisa una volta; `DbgPrint` salta il formato se non si logga | on | CPU minima | **integrare** |
| 469 | chiamate in coda come tail call garantite (`tools/tail_calls.py`, ultimo passo post-codegen) | on | stack e salti; **tocca tutte le funzioni generate**; il nostro post_codegen non è idempotente (memoria del progetto) | **integrare con prova**: build PC + `run_all` prima della console; profilo PGO nuovo obbligatorio |
| 470 | `tools/swap_sink_census.py` (solo analisi) | — | 0,2 % dei load in Katamari/RR6 | **integrare** lo strumento; misurare GTA IV prima di parlarne |
| 471 | codegen: regioni `mtmsrd` per thread invece di un mutex di processo | on | meno contesa se GTA IV usa `mtmsrd` nei suoi lock | **integrare**; contare i siti con lo strumento del port |
| 472 | `audio_client_workers`: un Audio Worker per client | on | GTA IV ha un client principale: effetto piccolo | **integrare**, default |
| 473 | `renut_dksh_unlocked_reads` | on | meno attese del render thread sulla cache DKSH | **integrare** |
| 474 | `heap_used_bitmap`: allocazioni per bitmap di pagine | on | allocazioni più veloci (streaming) | **integrare** |
| 475 | traduttore: flusso aciclico in linea invece della macchina a stati `switch(pc)` | on | shader più corti; **testo GLSL diverso** per quegli shader → chiavi DKSH nuove | **integrare**; cache offline rifatta |
| 476 | `renut_static_linear_textures` (build senza store card) | on | meno hash di texture lineari | **integrare** (si spegne da solo con le store card) |
| 477 | `me_constants_exact_extent` (renderer nativo) | on | non usiamo il renderer nativo | **integrare**, nessun effetto |
| 478 | ssasr: oggetti degli shader di Sunshine Tour (layer, −FLT_MAX, passi texel e reciproci della GPU, preshader) | on, esatto | meno ALU | **integrare** |
| 479 | `ssasr_present_uncompressed`; scan-out compute (off) | on / off | da misurare (GPU) | **integrare**, default |
| 480 | SMAA dopo il PS (vuoto), `--code-copy`, strumenti | — | strumenti | **integrare** |
| 481 | traduttore: export divisi, lanes giuste | on | correttezza (le ombre di Sleeping Dogs); cambia GLSL di alcuni shader | **integrare** |
| 482 | **`sd_renut_scale_ratio_keys`**: sampler e viewport chiavati sul rapporto di scala (texture che tremolano con la risoluzione dinamica) | on | **noi usiamo la risoluzione dinamica 540-720**: candidato diretto per il lampeggio di luci e insegne (FL1/FL2 aperti) | **integrare**, priorità alta |
| 483 | file di threading opzionale del port 400 senza i ritorni senza lock di `Event::Signal`/`Reset` | — | **nessun effetto**: le nostre build hanno `REX_THREADING_HORIZON_WAITS` OFF | **integrare** (file non compilato) |
| 484 | FPSCR seminato sui thread host che eseguono codice guest | on | correttezza del floating point | **integrare** |
| 485, 486, 490, 504 | strumenti (ImageBase, contenitori 0x0E, XDK nuovo, analisi) | — | strumenti | **integrare** |
| 487 | input NORMAL2 | off | — | **escluso** (resta off) |
| 488 | `xam_relaunch_titles` | off | GTA IV non si rilancia | **escluso** (resta off) |
| 489, 492 | playlist del titolo (WMA v2, MP3) e sostituti Opus | on | colonne sonore personalizzate: nessun uso | **integrare**, default |
| 491 | risposte vere alle occlusion query (sotto `renut_occlusion_real`) | off | R13 esclusa: GTA IV non scrive `EVENT_WRITE_ZPD` (doc 22 §32) | **escluso** (resta off) |
| 493 | `input_script` conta le pressioni | — | strumenti di guida | **integrare** |
| 494 | dispatcher senza fall-through per shader elencati | — | solo shader elencati | **integrare** |
| 495 | **uam: use-after-free e limite di liveness dell'allocatore di registri** | sempre | correttezza del compilatore; **il tag della cache resta `uam110-sw8-bnx4`**: le varianti già sulla SD non vengono ricompilate | **integrare** + controllo: `tools/uam_ab_compare.py` sugli shader di GTA IV; quelle diverse ricompilate offline |
| 496, 512 | `frame_cap = "Game"` diventa il default (intervallo di presentazione del gioco), letto anche in `D3D_InitializePresentationParameters` | "Game" | i nostri toml hanno `frame_cap = "Off"` esplicito (misure, DRS); sotto i 30 fps non cambia nulla | **integrare**; i toml di prova restano "Off"; quello della beta passa a "Game" quando supereremo i 30 |
| 497 | percorso pendente di `XamLoaderLaunchTitle` | — | correttezza | **integrare** |
| 498, 501, 502, 503 | traduttore: direzioni dei cubi nei registri, blocchi riordinati, ordine dei byte dei fetch legati, resolve sulle facce dei cubi | on, esatto | GTA IV usa cube map (riflessi delle auto): da guardare | **integrare** |
| 499 | **hash per pagina dei range in cache** | on | meno CPU per gli hash di buffer e texture | **integrare** |
| 500 | letture asincrone sovrapposte (`pgr3_io_async_min_kb`) | 0 (off) | lo streaming di GTA IV legge 32 KB alla volta a 8-12 ms (doc 22 §33.7) | **integrare off**, poi **A/B** nella prima sessione U46 (streaming) |
| 505 | catene STFS che finiscono a un hash illeggibile | — | correttezza (salvataggi/contenuti) | **integrare** |
| 506 | `dmc_upload_ring_reclaim` | on | sicurezza della memoria | **integrare** |
| 507 | `gears_fused_fp10_resolve` | off, quasi esatto | non esatto | **escluso** (resta off) |
| 508 | scanner degli shader UE3 | — | non è UE3 | **integrare** (strumento, inutile qui) |
| 509 | **predittore delle varianti shader** | strumenti | 24.3 | **integrare e calibrare** |
| 510 | **cache DKSH compressa (versione 2)** | lettore sempre | la SD da 54 MB a ~9 MB [stima ×6] | **integrare**; il nostro pacchetto beta non comprime finché la NRO non ha il lettore |
| 511 | `run_pc_verify.ps1` | — | strumento | **integrare** |
| 513 | `sasrt_export_cpu_wins`: la scrittura tardiva di un export di memoria scartata se la CPU ha cambiato la finestra | off, non esatto | GTA IV non ha il crash di SASRT | **integrato off** (default) |
| 514 | `sasrt_renut_kick_stream_copies`: copie dei vertex stream dinamici a ogni kick | off (~5 % del thread di gioco di SASRT) | nessun mesh esploso in GTA IV | **integrato off** (default) |
| 515 | memoria della stream cache: copie intere sovrapposte rifiutate, eviction al tetto, niente copie oltre il tetto con poca memoria | on, stessi pixel | meno memoria del render thread | **integrato**, default; `stream_cache_math_test` PASS |
| 516 | immagine dello swapchain senza blocco di memoria: present saltato invece del crash | on | robustezza | **integrato** |
| 517 | diagnosi: fault di lettura dell'heap fisico col contesto guest, bind provvisori, `sasrt_diag_fence_callers` | off | strumenti | **integrato** (off) |
| 518 | strumenti: `pass_nofxaa` per forma, nomi di `gpu_profile_summary.py` | — | strumenti | **integrato**; `nofxaa_shape_test` PASS |

Nessun port cambia le chiavi `t4_*` o i preset del progetto.

## 24.2 Conseguenze e ordine di lavoro

- **PGO**: 464, 467, 469 e 471 cambiano il codice generato (469 quasi ogni funzione). Il profilo U45 (sessione 1b) non
  passerà alla U46: `gcov-tool` scarta le funzioni con `cfg_checksum` diverso. **La U46 ha bisogno del suo
  addestramento** (sessione 3), da fare con `pgo_training_check.py` come per la 1b.
- **Shader**: 461, 475, 478, 481, 498, 501 e 502 cambiano il testo GLSL di parte degli shader o le costanti delle
  varianti: le loro varianti avranno chiavi nuove. La cache della SD resta valida per il resto (tag invariato), ma senza
  una cache offline nuova la prima partita U46 compilerebbe molto in gioco (scatti). Per questo il predittore (24.3) va
  insieme al sync.
- **Lista pipeline**: la versione 9 legge le liste versione 8 del port 419 (le nostre) spostando i campi: nessuna lista
  persa; i campi nuovi restano generici finché i draw non li registrano.
- **Procedura** (memoria U43): `ultimate/tools/ult_port_sync.py` con `ports.json` (461-512), ogni file in conflitto rifatto
  un port alla volta, i file degli hook (`d3d/hooks`, `d3d_native*`) uniti a mano; trappole note:
  `sdk/thirdparty/FFmpeg/config.h`, i duplicati in `switch_input_driver`, le definizioni FPCR di U23. Mai `git clean`;
  `app/generated` copiato prima di una build PC (post_codegen non idempotente).
- **Ordine**: (1) sessione 1b → U45 F; (2) sessione 2 → U45 beta; (3) sync U46 sul PC (build PC + Switch, `run_all`,
  test host dei port); (4) cache offline col predittore; (5) sessione 3: addestramento U46 + prima misura.

## 24.3 Il predittore delle varianti (port 509) e la cache compressa (port 510) per GTA IV

Cosa fa (`docs/shader-variant-predictor.md` della base): da una **lista pipeline** registrata (non da
`deko3d_variants.txt`) prevede le pipeline che il resto del gioco chiederà, guardando gli shader mai disegnati
(registri delle costanti, maschere dei fetch, GLSL), più le copie per ogni risoluzione 360-1080 e per dock/undock.
ssasr-nx: una gara = 18 % delle varianti note; col predittore 90 % a 33.904 varianti, 99 % a 72.246.

Per GTA IV:

1. **Campioni**. Abbiamo già due liste: `CACHE_SD/pipeline_list.bin` (accumulata in molte sessioni: la "verità" larga) e
   quella dopo l'addestramento 1b (copiata in `u45s1b/CACHE_SD`). Per la calibrazione serve anche un campione corto
   separato: nella sessione 3 un avvio con `renut_pipeline_list = "pipeline_list_sample.bin"` (la lista della SD non si
   tocca). Non nella 1b: con una lista vuota l'addestramento compilerebbe tutto e conterebbe il compilatore.
2. **Calibrazione**: `tools/predict_curve.py --sample CORTO --truth LARGA` → varianti e MB per l'80-99 % e lo score a ogni
   livello. Le soglie di ssasr-nx (95 %: 0,0908, 99 %: 0,0063) **non** valgono per GTA IV: si rimisurano.
3. **Risoluzioni**: la nostra risoluzione dinamica usa 540, 648 e 720 righe: codici di scala 4/6 e 0, la regola di
   `--res-copies` (`CodeForHeightLocked`) è la stessa della base. Con `--res-odd-heights` per le altezze dispari.
4. **Generici**: `--shipped-only` toglie le pipeline generiche con cui un draw specializzato disegna nell'attesa. Il
   nostro renderer le usa (varianti asincrone): prima di usarlo si controllano i record della console dopo una
   sessione; in dubbio si lascia spento.
5. **Dizionario e compressione** (510): `tools/deko3d_dksh_dict.py` su una nostra cache (≥ 6.000 varianti: la nostra ne
   ha ~9.800 dall'indice) → `--dksh-dict`. Serve Python 3.14 (`compression.zstd`). **Solo con una NRO che ha il lettore
   versione 2**: una NRO U45 taglierebbe la cache compressa (avviso della base).
6. **Controllo**: `tools/res_check.py` su una sessione a un'altra altezza; dopo la sessione 3, le compilazioni in gioco
   (`deko3d.log`) devono essere vicine a zero.

## 24.4 Audit di GTA V NX (LoLrD/gtav-nx, 379 commit fino al 2026-12-02)

Cos'è [codice]: GTA V 360 (TU27) ricompilato con ReXGlue, renderer **nativo** deko3d (`gtav/src/native`: cattura dei
draw al livello D3D, non l'emulazione del command processor di Renut), PGO+LTO. README: Legion Square 30 fps, guida
25-29 fps **con il 30 % di traffico**, **19-23 fps col 100 %** a clock standard: con la popolazione intera è dove siamo
noi. Molte delle sue tecniche le abbiamo già (sotto); le altre si adattano solo dopo aver trovato in GTA IV la funzione
equivalente (motori RAGE diversi: indirizzi, strutture e chiamate diverse; nessuna funzione si copia per indirizzo).
Licenza GPL-3.0: si prendono idee, il codice solo con attribuzione.

| Tecnica GTA V NX (commit) | In Theft4 | Trasferibile | Impatto [stima] | Rischio |
|---|---|---|---|---|
| Modo flush FPCR unico, scritture saltate | **già** (U23, `gta4_fpcr_one_mode`) | — | — | — |
| Voci silenziose, bus di riverbero e mixer saltati | **già** (`gta4_anx_mix_silent`, `reverb_idle`) | — | — | — |
| Decoder XMA senza allocazioni, cache dei frame decodificati | **già** (`banjo_xma_frame_cache`) | — | — | — |
| Biquad audio nativi, in singola precisione | **in parte** (`gta4_hand_biquad`, precisione da verificare) | sì | 1-3 % di un core | basso (ascolto) |
| Wave player in loop silenziosi aggiornati ogni N frame del mixer; massimo 16 decodifiche per frame | no | sì, nel nostro mixer | 5-10 % di un core [stima] | medio (audio) |
| Aggiornamento del controller audio con periodo minimo (50 ms), al periodo del gioco solo in cutscene | no | da verificare su `AudioUpd` (il thread principale lo aspetta a ogni frame) | alto se riduce l'attesa del main | medio-alto |
| Ritmo dei frame dal port invece dell'attesa dei frame audio da 16 ms | no | **da indagare**: in GTA IV il main aspetta il semaforo 0xf8000fe8 di AudioUpd a ogni frame | alto [stima] | alto (sincronia) |
| Risveglio del decoder XMA una volta per frame del mixer | **in parte** (`audio_xma_kick_wake_idle_only`, off) | A/B | piccolo | basso |
| Thread audio sopra gli altri thread guest | **già** (0x2D/0x2A) | — | — | ma vedi doc 22 §33: con lock condivisi serve il layout U45 |
| Attese su indirizzo invece di mutex+condvar; risveglio di un solo waiter | **già** per i semafori (`thread_semaphore_address_wait`, `thread_semaphore_wake_one`, port 192); eventi auto-reset da verificare | eventi: sì | piccolo | basso |
| Ricerca degli oggetti con lock in lettura invece della regione critica globale | **in parte** (port 401 `kernel_handle_lookup_striped`, off) | A/B | 1-2 % [stima] | basso |
| Cache per thread davanti a `malloc` di newlib | **in parte** (`blur_small_alloc_mb`) | confrontare | piccolo | basso |
| **Codice caldo della NRO su blocchi da 2 MB** all'avvio (meno TLB miss) | **già** (correzione U46: kameo-nx `switch_code_blocks.cpp` e ssasr-nx L24, attivi: il log U44 dice "[code blocks] text 55956 KB and read-only data 11500 KB and data now on a copy in line with 2 MB blocks") | — | — | — |
| **Funzioni ordinate dal profilo della città** (LTO, nomi rinominati) | no (solo il partizionamento PGO caldo/freddo) | sì | 1-3 % [stima] | basso |
| **Decoder LZX nativo** (blocchi allineati) | **no** | sì: lo streamer di GTA IV fa LZX (~11-12 % di un core) | lo streamer −50 % [stima], meno pop-in | medio (differenziale) |
| Nativi di funzioni calde con **controllore differenziale** (cull, bound, pack, gather, pose, quaternioni, attraversamento della scena, culling impacchettato, test di occlusione box/tile, mixer delle voci, resampler 16 bit, `powf` di una lane) | **in parte** (`banjo::hot`, mixer `sub_8216D7E0`, nativi U2x) | sì, sulle funzioni calde di GTA IV (`pgo_counts.py`, `thread_samples.py`) | il più grande in totale: 10-25 % di CPU [stima] | medio (un checker per ognuna) |
| Prefetch di blocchi guest da 128 byte su `dcbt`; `dcbz` che pulisce 128 byte | **in parte** (modi `dcbt` presenti) | verificare il modo 128 | piccolo | basso |
| Memo dei draw (costanti, layout, pipeline di un draw già preparato), pacchetti di stato che nessuno legge saltati, confronto solo dei registri letti | **in parte** (delta marcati ssasr #2, MD2) | sì nel nostro render thread | 5-15 % del render thread [stima] | medio |
| Draw inline consecutivi uniti; rect list espanse sulla CPU | no | da contare in GTA IV | piccolo-medio | basso |
| Shader caricati su un worker, draw saltati finché pronti | **già** (varianti asincrone, generiche) | — | — | — |
| Tempo massimo per frame per creare texture | no | sì (legato alle texture rilasciate in blocco, doc 22 §33.7) | meno scatti | basso |
| Riflessi a cubo ridisegnati ogni N frame; ombre del sole ogni N frame (poi tornati a ogni frame) | no | **approssimazione temporale**: solo se l'immagine resta uguale a occhio | GPU 5-10 % [stima] | medio (visivo) |
| Timeslicing delle animazioni non del giocatore; un passo di fisica a frame | no | **GTA V NX li ha tolti** dopo le prove | — | alto: esclusi |
| Script rallentati, popolazione/traffico/LOD ridotti | no | **esclusi** dal vincolo 100 % popolazione | — | — |
| Profilo apm GPU 460,8 + memoria 1600 MHz in portatile | no (`RexSwitchApmAllowRam1600` esiste, spento) | è una configurazione ufficiale, non overclock, ma la memoria non è quella standard del portatile: **decide l'utente** | banda +20 % | nessuno tecnico |

## 24.5 Inventario delle ottimizzazioni ancora possibili (CPU, GPU, renderer, NPC, animazioni, fisica, collisioni, streaming, memoria)

Dove va la CPU a clock standard [SW, U44 s2 fascia 1, % di un core]: thread principale 62,8, render di Renut 57,6,
render di GTA IV 55,2, mixer 47,5, 3 task worker 55,7, RageAudio 21,0, animazioni 17,2, XMA 6,7, uam 6,5, AudioUpd 5,9.
L'audio da solo vale **~81 % di un core**.

| # | Intervento | Area | Impatto [stima] | Difficoltà | Rischio | Prima prova |
|---|---|---|---|---|---|---|
| I1 | Path/streamer/disco/uam liberi di lasciare il core 3 (U45) | scheduling | elimina i blocchi; streaming più puntuale | fatto | basso | sessione 2 |
| I2 | **Mixer NEON**: la somma delle voci e il resampler del mixer nativo in NEON a 4 lane, voci silenziose fuori dal ciclo | audio | mixer 47 → ~25 % di un core | media | medio (confronto PCM bit a bit sul PC) | `wav_stats.py` |
| I3 | Wave player in loop silenziosi ogni N frame; tetto di decodifiche XMA per frame (GTA V NX) | audio | 5-10 % di un core | bassa | medio | A/B |
| I4 | Il thread principale che aspetta AudioUpd a ogni frame (semaforo 0xf8000fe8): misurare quanto aspetta (`wait_chains.py`), poi sganciarlo come GTA V NX | sincronia | alto se l'attesa è grande | media | alto | censimento delle attese |
| I5 | **Nativi delle 10-20 funzioni guest più calde** (GJK `sub_8294E390`, broadphase `sub_828E4288`, pose, skinning, culling) col controllore differenziale | fisica, collisioni, animazioni | 10-25 % della CPU | alta | medio | `pgo_counts.py` sul profilo 1b |
| I6 | **LZX nativo** per lo streamer | streaming | streamer −50 %; meno pop-in | media | medio | test differenziale sui file RPF |
| I7 | ~~Codice caldo su pagine da 2 MB~~ (già attivo, vedi 24.4); funzioni ordinate dal profilo | CPU tutta | 1-3 % | media | medio | build A/B |
| I8 | Rilascio delle texture con soglia in secondi e solo quanto serve (dalle più vecchie), tempo massimo per frame di ricreazione | renderer, scatti | meno raffiche, meno pop-in | bassa | basso | contatori in `renut_*.log` |
| I9 | Memo dei draw e pacchetti di stato non letti saltati nel render thread di GTA IV/Renut | renderer CPU | 5-15 % dei due render thread | media-alta | medio | profilo del render thread |
| I10 | Port 482 (chiavi sul rapporto di scala) e 466 contro il lampeggio di luci e insegne | grafica | correttezza | sync | basso | foto + sessione |
| I11 | Port 500 (letture asincrone) | streaming | latenza delle letture | bassa | basso | A/B |
| I12 | Ricerca degli oggetti del kernel senza lock globale (port 401) | sincronia | 1-2 % | bassa | basso | A/B |
| I13 | Approssimazioni temporali della GPU (riflessi a cubo delle auto ogni 2 frame, cascata lontana delle ombre a frame alterni) | GPU | 5-10 % della GPU | media | medio (visivo) | solo quando la GPU sarà il limite |
| I14 | **Renderer nativo al livello D3D** (come GTA V NX: niente command processor emulato) | renderer | il più grande: i due render thread (113 % di un core) ridotti di molto | molto alta | alto | progetto a parte (il lavoro `gta4_native` del 2026-10 è fermo) |
| I15 | AI e animazione dei pedoni lontani aggiornate a frame alterni (stesso numero di pedoni) | NPC | 5-10 % [stima] | alta | alto: GTA V NX l'ha tolto | solo con prova visiva |

Ordine proposto: I1 (fatto) → sync U46 con I10-I12 → I2, I3, I6, I8 (sicuri, misurabili) → I5 e I7 (grandi, a lotti con
il controllore) → I4 → I9 → I13 quando la GPU limita. I14 e I15 restano ambizioni, scritte qui per non perderle.

## 24.6 Release finale (non per la beta)

Le icone dei suggerimenti a schermo mostrano i tasti Xbox: da decidere tra immagini delle vignette sostituite o comandi
rimappati. Nessuna modifica adesso (richiesta dell'utente).

## 24.7 U46: il sync fatto e le prime misure sul PC (2026-12-03)

**Sync.** La base è ora **d7df3344 (port 518)**, l'ultimo commit di `origin/main` (`git ls-remote`: HEAD = d7df3344,
2026-12-03). Fatto nel worktree `C:\dev\t4-u46` (ramo `u46-sync`, commit 8b9943e: 13 commit della base, port 461-518),
poi unito a `sync-clean` con un merge normale (b4542bc, nessun reset). Esito per file: 115 applicati puliti, 42 nuovi, 41
saltati (solo Katamari / strumenti della base già nostri), conflitti risolti a mano in `xobject.cpp` (nota DG3 + lambda
`GuestWaitRelease` del port), `banjo_renut_tuning.cpp` (descrizione SMAA + `banjo_renut_smaa_also_after_ps`), `draw.cpp`
(il confronto spec-keep con `dims_epoch`; `SasrtSpecWordsOf` col nostro argomento `blend_control`), `deko3d_variant_cache.py`
(port 461 e 509). Gli hook XDK (`d3d_native.h`, `hooks/device.cpp`, `hooks/state.cpp`) uniti a tre vie senza conflitti e
riletti. Test host del sync: `heap_used_bitmap`, `scale_ratio_keys`, `stream_cache_math`, `upload_ring_sizes`,
`tail_calls`, `no_fallthrough`, `nofxaa_shape` **PASS**. La matrice completa: 24.1 (461-511) e le righe 513-518 sopra; 512
con 496. Nessun default della base cambiato.

**Predittore (509), calibrato su GTA IV** [PC, `predict_curve.py`]: campione corto = la lista del primo avvio U44
(`u44/AVVIO1-U42`, 651 record, la lista della SD era stata azzerata in U44), verità = la lista della SD dopo la 1b
(793 varianti di stadio). Il solo avvio copre già il **93,8 %** (744 di 793): GTA IV ha un insieme di varianti compatto. Col
predittore il massimo raggiungibile sale al **97,4 %**; il **95 %** costa 4.034 varianti previste (~60 MB) a **score ≥
0,1022** (la soglia di ssasr-nx era 0,0908), il 97 % 10.357 (~154 MB); il 99 % non si raggiunge da questo campione.
Previsione dalla lista 1b: 30.716 pipeline (`out/u46/predict/predicted-1b.txt`); a 0,1022, con la lista e i generici,
7.396 varianti di stadio, 4.404 già nella cache della SD: **~3.000 da compilare sul PC**, da fare con il pacchetto GLSL
della NRO U46 (il sync cambia il testo di parte degli shader). `tools/ultimate/gta4_dksh_cache.py` passa ora
`--predicted` e `--predicted-min-score` allo strumento della base.

**Già fatto, verificato (correzioni all'inventario 24.5)**: codice, dati in sola lettura e dati della NRO su blocchi da 2
MB (attivi dalla U44 almeno); FP con un solo modo FPCR e forme "single" dimostrate; `BSWAP128` = `rev64`+`ext`; `dp_ps` con
`vaddvq`; il thread principale che esegue la broadphase mentre aspetta (MH1: nessun guadagno, U43). Non c'è più una leva
generica di codegen o di sistema da prendere: il resto è lavoro specifico di GTA IV (24.5 I2-I5, I9, I15).

## 24.8 U46 costruita (2026-12-03)

Fatto secondo 24.2: regen, test host, pacchetto shader e cache col predittore, build LTO (N, senza PGO) e build di addestramento (T); il resto in doc 22 §34. L'ordine che resta: sessione 1 U46 (addestramento + lampeggi) → `tools/ultimate/run_packages/u46/finish_u46_pgo.ps1` → sessione 2 (U45 F contro U46 PGO). Correzioni a questo documento: la cache della SD non resta "valida per il resto" in pratica: 1.200 shader su 1.370 hanno testo nuovo (24.2); uam (495) dà gli stessi byte di prima su tutti gli shader di GTA IV.
