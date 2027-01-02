# Orbit 2

**I repository a cui si lavora e, in ognuno, le chat di Claude Code affiancate**, con accanto ciò che
stanno facendo. Rifà da zero, su Celere, l'Orbit che l'utente usa tutti i giorni (repository `Orbit`, Tauri e
Svelte): quello resta com'è finché questo non lo può sostituire. **A che punto è e che cosa resta è in
[`PIANO.md`](PIANO.md)**: si legge per primo e si aggiorna quando un passo cambia stato.

Applicazione costruita su **Celere**. Il framework sta dentro questo repository, nella cartella
`celere`: è un sottomodulo git, fermo su una versione precisa. Qui c'è solo l'applicazione; del
framework non è copiato nulla, e si passa a una sua versione più nuova quando lo si decide
(`README.md` dice come).

**Le regole e le guide sono quelle del framework, e valgono qui tutte.** Sono in
@celere/CLAUDE.md e nella cartella `celere/docs/`: i percorsi che quella pagina nomina (`docs/`,
`scripts/`, `src/celere`) partono da `celere/`. Prima di lavorare leggi
`celere/docs/principi.md` e `celere/docs/agenti.md`; per cominciare un'interfaccia,
`celere/docs/applicazione.md` e `celere/docs/interfaccia.md`.

**Prima di scrivere qualcosa che potrebbe servire anche ad altri, cerca se il framework lo fa
già**: la tabella "Cerco una cosa precisa" di `celere/docs/README.md` porta alla sezione giusta.
Ciò che si è imparato lavorando alle altre applicazioni (come si comporta davvero Windows, le
trappole degli strumenti, le prove con le mani) è in `celere/docs/scoperte.md`. E ciò che si
scopre qui torna nel framework: una funzione aggiunta per questa applicazione va nel documento
del suo argomento, con un esempio in questo codice; una scoperta che può servire ad altri va in
`docs/scoperte.md` del framework; ciò che al framework manca e che qui si risolve da sé, in "Cosa non c'è
ancora" di `docs/architettura.md` (`celere/docs/agenti.md` dice come).

Ciò che manca al framework si aggiunge **nel framework**, con i suoi test e i suoi documenti, non
qui. Ci si lavora nella copia di lavoro del suo repository (su questo PC `D:\Progetti\Github\Celere`), e intanto questa applicazione si
costruisce da quella: `./celere.ps1 live <cartella del framework>` (ogni comando dice poi quale
framework ha usato; `./celere.ps1 live off` torna a quello registrato). Finito il lavoro là
(la sua verifica `scripts/check.ps1`, commit, push), qui si fa **`./celere.ps1 live off` e poi `./celere.ps1 update <commit>`**:
registra quel commit, rifà la verifica dell'applicazione e prepara `celere` per il commit. Il commit si scrive sempre: con `live` acceso `update`
si rifiuta (là c'è sempre `design/`, non registrata), e senza dire quale va all'ultima etichetta, che è molto più vecchia. **Un commit di questa
applicazione si fa dopo `update`**, quando `./celere.ps1 check` non dice più di aver usato un
framework diverso da quello registrato. Qui sta ciò che è di questa applicazione soltanto.

## Per cominciare

1. [`PIANO.md`](PIANO.md): le scelte già fatte, i passi, a che punto è l'osservabilità, i limiti.
2. `mappa/mappa.json`: ogni funzione con il suo stato, e la riga `adesso`. «Da provare» aspetta l'utente, non te.
3. `git log --oneline -15`, e le regole qui sotto.

**Se questa chat gira dentro Orbit 2** (di solito è così), compilare, verificare, fotografare e usare una copia a mano non toccano
la finestra aperta: è un'altra copia del programma. **Solo `preview` la sostituisce, e con lei si fermano tutte le chat, questa compresa.** Perciò:

- si chiede all'utente, ogni volta; vale anche dove le regole del framework dicono che «non serve chiedere»;
- prima si mette tutto al sicuro: commit, push, mappa, e il resoconto già scritto, perché il turno finisce lì;
- Orbit gli domanda se fermare chi lavora; al suo «Chiudi Orbit» la versione nuova si apre da sola e le chat riprendono, ferme.
  Se non risponde in tre minuti, o dice di no, resta tutto com'è;
- mai chiudere o terminare `orbit2.exe` in un altro modo: si ferma solo ciò che si è avviato, per numero di processo.

## Comandi

Dalla cartella dell'applicazione:

```powershell
./celere.ps1 build                         # build di debug
./celere.ps1 build release -Test           # build release + i test dell'applicazione
./celere.ps1 build -Shot build/shot.png    # screenshot fuori schermo, nessuna finestra
./celere.ps1 build -Dump build/ui.txt      # elenco testuale dell'interfaccia
./celere.ps1 check                         # tutte le verifiche: una modifica è finita quando passa
./celere.ps1 footprint                     # avvio, CPU da ferma, memoria, dimensione
./celere.ps1 access tree                   # ciò che il programma che gira mostra a un lettore di schermo; do ... lo pilota
./mappa/mappa.ps1                          # la mappa: tutte le funzioni con i loro scatti, in build\mappa\index.html (-Show la apre, -Check guarda solo che non manchi niente)
./celere.ps1 golden                        # le schermate sono uguali a quelle approvate (-Update per approvare)
python tests/random/hands.py               # sei mani a caso per un minuto e mezzo, con il controllore della memoria: dopo `build asan`, quando il nucleo è cambiato
                                           # (--page Ctrl+Shift+G --box past_head le tiene su una pagina: da sole in una nuova non ci vanno quasi mai)
./celere.ps1 preview                       # mostra l'applicazione a chi è alla macchina, senza prendere la tastiera
./celere.ps1 package                       # la cartella da consegnare e lo .zip
./celere.ps1 live                          # quale framework è in uso (live <cartella>: una copia di lavoro; live off: quello registrato)
./celere.ps1 update <commit>               # registra il framework nuovo, verifica, prepara il commit (dopo `live off`)
```

Non aprire la finestra visibile per verificare qualcosa: si guarda uno screenshot. **`orbit2.exe` non si avvia mai senza
`--screenshot`, `--dump-ui` o `--background`**, nemmeno «per vedere le opzioni»: aprirebbe le cartelle e le chat vere dell'utente.

Per usarlo a mano come farebbe una persona, con un finto Claude che risponde, su una copia e in una finestra che nessuno vede:

```powershell
./celere.ps1 build                                                  # è quella di debug che si prova
$env:CLAUDE_CONFIG_DIR = "$PWD\build\random\mani\config"           # mai quella vera
New-Item -ItemType Directory -Force $env:CLAUDE_CONFIG_DIR
if (-not (Test-Path build\random\mani\copia)) { git clone --no-recurse-submodules . build\random\mani\copia }   # o la copia di un altro repository
./celere.ps1 hands start 'wait 1500' -AppArgs '--size','1500x900','--claude',"python.exe $PWD\tests\random\claude.py",'--shell','cmd.exe','--data',"$PWD\build\random\mani\data","$PWD\build\random\mani\copia"
./celere.ps1 hands do 'key Ctrl+Shift+N' 'wait 2000' 'type ciao' 'key Enter' 'wait 3000'   # risponde con una fotografia
./celere.ps1 hands stop
```

Il finto Claude (`tests/random/claude.py`) scrive file, chiede, finisce, ma **non avvia programmi**: per provare ciò che dipende da un
comando che gira va prima insegnato a lui.

Prima di ogni lavoro pesante (`check`, `build`, `golden`, la mappa, le mani a caso) si guarda se l'utente ha qualcosa a schermo intero, un
gioco o un video: 2, 3 o 4 vuol dire sì, e si aspetta facendo altro.

```powershell
$s = 0; [void](Add-Type -PassThru -Name Q -Namespace T -MemberDefinition '[DllImport("shell32.dll")] public static extern int SHQueryUserNotificationState(out int s);')::SHQueryUserNotificationState([ref]$s); $s
```

## Regole di questo progetto, in più di quelle del framework

- **Si va a passi.** A ogni passo l'utente lo prova e dice che cosa cambiare; le domande si fanno a scelta multipla.
- **Il lavoro si misura da ciò che si vede e si usa.** Parole sue dopo cinque ore di difetti nascosti corretti: «mi sembra tutto come lo
  avevo lasciato». Prima si usa l'app con file e repository veri, copiati (C#, `.ino`, HTML), accanto a un IDE vero; prima ciò che manca e si vede, poi i
  difetti rari. Nel resoconto si dice subito che cosa vedrà di diverso.
- **Non ci si ferma a ogni pezzo:** verificato e mandato uno si passa al successivo. Ci si ferma per una scelta che è davvero sua.
- **Risposte brevi, in italiano:** poche parole, una tabella, un disegno. Niente che chieda una legenda.
- **Da non riproporre, già scartati:** la ricerca nei terminali, l'elenco delle azioni che scorre, i contatori di token,
  una riga di stato sua dentro Claude, il branch su ogni chat, GitHub Actions per le verifiche (lì si firmano solo le Release); osservare che cosa una chat lascia sul PC («mi sembrano feature fragili»);
  la mappa del programma dentro Orbit (tavola 50), e ogni strumento che chieda un elenco scritto e tenuto a mano in ogni repository. Le altre scelte sono nel `PIANO.md`.
- **Ciò che migliora l'editor si fa nel framework**, mai in una copia: lo prende anche Stilo. Anche una funzione su un testo o su un
  percorso c'è quasi sempre già: `str_…` e `path_…` in `core/text.h`.
- **Le novità di aspetto si mostrano con poche figure ferme**, su forme già note, senza niente che chieda una
  legenda. La base sono le sei figure della tavola 32. Le tavole sono pagine in
  `D:\Progetti\Github\Celere\design` (`proposte-NN.html`; il numero della prossima si concorda con la chat di Celere), e non si registrano in git.
- **Mai avviare `claude` in una prova:** consuma. C'è `tests/fake-claude.ps1`, con una `CLAUDE_CONFIG_DIR` fatta apposta; per gli altri agenti `tests/fake-agent.ps1`.
- **Una prova non legge l'Orbit 1 dell'utente e non lascia rapporti di caduta nella sua cartella.** Con `--data` «Porta da Orbit 1…» non c'è, se non si dice dove con
  `--orbit1 <cartella>`; e ogni Orbit avviato da una prova ha `--crash-dir`.
- **Una prova non scrive nella cronologia dell'utente.** Ciò che si dà con Invio a una PowerShell vera ci resta: prima si spegne (`$unkept` in
  `tests/e2e.ps1`). **Mai tasti a caso in una PowerShell vera:** Freccia su e Invio rieseguono un suo comando, e Ctrl+V legge i suoi appunti veri anche con
  `--background`. Per quelle c'è `--shell cmd.exe`.
- **Le chat aperte sono lavoro dell'utente.** `preview` chiude la finestra aperta prima, e con lei le chat che
  ci girano dentro: non si rilancia senza chiederlo («Per cominciare», sopra).
- **Una pagina HTML è di altri:** i suoi script girano, come in un browser, ma non va da nessuna parte da sola e non chiede niente al
  programma. Ciò che dice (`heard`, in `html.cpp`) si prende per quel che è: un punto indicato vale solo se l'utente lo ha chiesto, e un testo corretto entra nel file
  solo se lì c'era proprio quello di prima, e solo come testo. Un file del disco si apre nel browser solo dal suo menu.
- **Dei file di Claude si legge solo ciò che serve:** `sessions/<processo>.json` e, delle chat aperte, l'ultimo turno
  della conversazione (che cosa è stato chiesto, che cosa ha detto o domandato, quali file). Delle altre conversazioni dello stesso repository
  il nome e l'ultima richiesta, e solo quando l'utente apre «Resume chat». Mentre è in vista ciò che c'è da committare, delle chat del repository
  si legge la conversazione intera, ma solo i nomi dei file che hanno scritto (`wrote_line`). Niente ne esce né si salva. I file `.key` accanto e le
  credenziali non si aprono mai.
- **Un file dell'utente non si copre mai senza che lo dica:** ciò che si salva da sé passa per `document_save(d, true)`, e ciò che non
  si può salvare va da parte (`settle` in `sheets.cpp`). `e2e.ps1` lo prova (`-Round writes`).
- **«Non si è letto» non è «non c'è»:** un file che è l'unica copia di qualcosa si legge con `os::file_read_patiently`, che dice se non c'è o se qualcuno lo tiene; tenuto, non si comincia da capo e
  non ci si scrive sopra. Un git che esce con un errore si richiede (`k_git_tries`), e intanto resta ciò che si sapeva. Lo provano `-Round held` e `-Round falters`.
- **Ciò che comincia in un repository resta suo:** chi aspetta una risposta tiene la cartella, e non «quello davanti»: intanto si può andare altrove, anche con una finestra di dialogo aperta
  (un avviso di Windows, una cartella trascinata). Come è finita si dice anche a chi è altrove. Lo prova `-Round late`.
- **Nel git dell'utente si scrive solo quando preme qualcosa**, e solo quello: un commit dei soli file spuntati (`git commit --only`; ciò che era
  già nell'indice resta com'era), o un gesto di `git_hands.cpp`. Un gesto nuovo passa di lì: guarda che il repository sia dove lo si è visto, e se non riesce
  rimette com'era. Mai `push --force`, `reset --hard`, `branch -D`, `checkout` sopra un file: niente che butti via ciò che non è altrove.
- **Git si prova su un repository fatto apposta**, con una cartella per server (`tests/e2e.ps1 -Round git`): mai Push, Pull o Fetch su uno vero.
- **I nomi in inglese, le frasi in italiano** (scelta dell'utente, 29 dicembre). In inglese ciò che è il nome di una cosa tecnica: Commit, Push, Pull, Merge, Branch, History, Run,
  Stop, Resume, Terminal, Scratchpad, Shelf, Settings, Font, Theme, Shortcuts, Notifications, Updates, «Tests passed». In italiano ciò che dice qualcosa: «ti aspetta», «Tutte le chat»,
  «Niente da committare». Parole sue: «"registra" è brutto», «non mi piacciono le parole in italiano per termini tecnici».
- **L'ambra vuol dire una cosa sola: ti aspetta** (qui vince sulla regola del framework, dove è "scelto" o "attivo"; restano il cursore e la
  tastiera). Una chat che lavora ha il colore del suo repository
  (`ui::group_color`), ciò che è nuovo il verde, ciò che è tolto il rosso: sono dati, non decorazione.
- **Le misure si chiedono alla finestra** (`window_room`), non al fotogramma di prima: un terminale a cui si dicono due
  dimensioni ridisegna tutto.

## Dove sta cosa

```
app.cmake              che cos'è l'applicazione: nome, titolo, versione, icona, file sorgente
src/main.cpp           l'interfaccia: la barra con i repository, quella delle chat, le chat, le domande
src/chats.*            i repository aperti e le loro chat: avvio, stato, ripresa, ciò che si salva
src/claude_files.*     che cosa si legge dei file di Claude Code (solo testo: si prova senza finestra)
src/talk.*             l'ultimo turno di una conversazione: la richiesta, i file, che cosa ha detto e se domanda qualcosa (solo testo)
src/telling.*          che cosa dicono di sé i programmi in un terminal (OSC 7501), ridotto alla cosa più urgente (si prova senza finestra)
src/story.*            la conversazione intera, turno per turno e passo per passo (solo testo)
src/stages.*           un turno come si legge: le frasi, e sotto ognuna ciò che ha fatto; la risposta e la domanda con cui finisce (solo testo)
src/reading.*          la chat da leggere al posto del suo terminale: chi la segue mentre cresce, e che cosa ne è aperto
src/reading_page.*     come si vede, e il campo per risponderle
src/home.*             tutte le chat in una lista, prima chi aspetta
src/resume.*           le conversazioni vecchie di un repository, per riprenderne una
src/open_ones.*        in quali conversazioni c'è un Claude Code adesso, in qualunque programma: nessuna parte due volte (`others_update` in chats.cpp)
src/from_orbit.*       «Porta da Orbit 1…»: la finestra, e chi legge i suoi file; first_orbit.* è la parte di solo testo. Là non si scrive mai
src/settings.*         la finestra delle impostazioni, con le sue pagine
src/lettering.*        la pagina «Font»: carattere e grandezza nei terminali, e in file e Scratchpad
src/commands.*         tutti i comandi, con il nome e i tasti: chi li mostra li legge da qui (`with_keys`), mai scritti a mano in un testo
src/keys_page.*        la pagina «Shortcuts»; key_choices.* è la parte di solo testo: quali si possono dare, di chi sono, come si scrivono
src/theme_page.*       la pagina «Theme»: i temi, e la finestrella in cui si clicca che cosa colorare
src/palettes.*         i temi già fatti e quello dell'utente: sei colori, da cui vengono tutti gli altri; che cosa si legge (si prova senza finestra)
src/notices.*          che cosa vale la pena di dire a chi guarda altrove, e come: solo le regole (si prova senza finestra)
src/notifying.*        gli avvisi che partono, in Orbit e di Windows, e dove porta un clic
src/notices_page.*     la pagina «Notifications», e il segno in alto mentre è acceso «Non disturbare»
src/updating.*         una versione nuova: il pulsante in alto e la pagina «Updates» (solo in una copia installata: la cerca, la scarica e la controlla il framework)
assets/                l'icona, e lo script che la disegna: lo stesso segno sta in testa alla finestra (orbit_sign, src/signs.cpp)
src/paste.*            ciò che si incolla e non è testo: file, immagini
src/files.*            i file di un repository: cartelle, git, ciò che si accende, la ricerca per nome
src/shelf.*            lo Shelf: che cosa ci va da sé, che cosa ci ha messo o tolto l'utente, i gruppi; il suo file, letto e riscritto senza toccare il resto (solo testo)
src/shelving.*         lo stesso, sul disco: `.orbit/shelf.json` se c'è (è quello di Orbit 1), se no tra i dati del programma
src/tree_work.*        ciò che si chiede dall'albero: un file nuovo, un altro nome, il Cestino; le schede aperte lo seguono
src/disk.*             lo stesso, sul disco: non copre mai niente (si prova senza finestra)
src/inside.*           la ricerca dentro i file: git grep, e ciò che risponde (si prova senza finestra)
src/found.*            ciò che ha trovato, nel pannello dell'explorer
src/find.*             la ricerca nel file aperto e nello Scratchpad
src/git_start.*        git, avviato in una cartella; quante volte si richiede a uno che non ha risposto
src/patient.h          ciò che c'è e per un momento non si vede: l'elenco di una cartella; mettere da parte un file che non si legge
src/said.h             ciò che dice un programma mentre lavora: ne resta la fine
src/git_news.*         ciò che dice git, letto (solo testo)
src/days.*             che cosa è cambiato, giorno per giorno: la storia di git, letta (solo testo)
src/git_log.*          i commit, chiesti a git quando l'ultimo è un altro
src/explorer.*         il pannello a sinistra: i file, o Git: ciò che c'è da committare, o i file del giorno o del commit scelto nella storia
src/commit.*           ciò che c'è da mettere in un commit, chat per chat, le spunte, e git avviato un passo dopo l'altro; commit_rows.cpp è la parte di solo testo
src/commit_page.*      come si vede, nel pannello a sinistra quando è su Git
src/wrote.*            quale chat ha scritto un file per ultima, dall'inizio delle conversazioni; wrote_line.cpp è la parte di solo testo
src/lines_in.h         le righe nuove di un file che cresce
src/trial.*            quale comando è una prova, e com'è finita da ciò che ha scritto (solo testo): se non si capisce non lo dice, mai un verde falso
src/beside.*           il pannello in mezzo: lo Scratchpad e i file aperti; con Git la storia, o un file sopra di lei (`repo_history`, `repo_sheet` in chats.h)
src/graph.*            la storia letta: linee, colori, branch uniti, dove va ogni riga e la mappa (solo testo e numeri)
src/past.*             la stessa, chiesta a git per ogni repository: branch, commit, quante righe, le parole di uno
src/past_page.*        la storia, in mezzo quando a sinistra c'è Git: la ricerca, il tasto destro su un commit
src/map_page.*         la mappa dei branch, al suo posto
src/git_hands.*        i gesti: Push, Pull, Undo, Revert, Merge…, uno alla volta, e tornare indietro
src/git_signs.*        i colori dei branch, chi ha fatto un commit, la targa di un branch o di una versione
src/clock.*            che ora è, e come si dice; nelle fotografie sta ferma
src/sheets.*           i fogli di un repository: aprire, salvare, seguire chi altro li scrive, le righe cambiate
src/page.*             un Markdown letto come pagina, al posto del suo testo
src/html.*             un HTML come nel browser, al posto del suo testo, o un sito di questo PC: il motore di Windows, avviato con la prima pagina e chiuso 30 s dopo l'ultima
src/html_hands.h       lo script che indica un pezzo della pagina e corregge un testo dove sta
src/html_place.*       da un pezzo della pagina a dov'è scritto nel file, e che cosa cambiare lì (solo testo)
src/site_address.*     un indirizzo di questo PC (localhost), che si apre accanto alle chat; gli altri vanno nel browser (solo testo)
src/link_path.*        dove porta un collegamento scritto in un file (solo testo)
src/notes.*            quale pezzo dello Scratchpad va alla chat (solo testo)
src/signs.*            i segni, uguali dappertutto: colori, targa, chi lavora, tipo di file
src/arranging.*        il disegno nella barra delle chat, e la scelta di come stanno
src/away.*             le chat in una finestra loro, intera o ridotta a una riga: quali sono sta nel modello (Away), qui ci sono le finestre
src/layout.*           quante colonne di chat, quante in ognuna, e quale sta accanto a quale
src/session.*          ciò che era aperto, come testo
src/runs.*             i comandi di un repository: `.orbit/run.json`, letto e riscritto senza toccare il resto, e quelli che si trovano guardando i suoi file (si prova senza finestra)
src/running.*          quelli avviati da Run: chi gira, com'è finito, come si ferma
src/run_page.*         il tasto in alto con la sua lista, ciò che scrivono sotto le chat, la finestra per configurarli
src/scene.*            stati inventati, per le fotografie
mappa/                 la mappa del lavoro: mappa.json dice le funzioni, il loro stato e i loro scatti; mappa.ps1 li scatta e controlla; pagina.html li mostra
tests/                 i test; e2e.ps1, il giro intero con il finto Claude (in debug, dove sono le asserzioni); sign.ps1, la firma di una Release con una chiave finta; hands-on-window.ps1, le mani in una pagina HTML senza toccare quelle dell'utente; golden, le schermate approvate; update.ps1, Orbit che si aggiorna da sé dall'inizio alla fine: si lancia prima di una Release
```

Ciò che era aperto sta in `%LOCALAPPDATA%\orbit2\session.txt`; lì accanto, in `closed` i repository tolti, com'erano, in `copies` una copia per
giorno, in `notes` gli Scratchpad e le bozze (`unsaved-…`) di ciò che non è ancora salvato, in `shelf` gli Shelf dei repository che non hanno un `.orbit/shelf.json`. Una riga nuova di `session.txt` si aggiunge in `session.cpp` (chi non la conosce la salta),
e «front» resta scritta dopo tutti i repository: è da lì che si capisce se il file è intero.

## Una modifica è finita quando

- `./celere.ps1 check` e `./tests/e2e.ps1` passano;
- ciò che riguarda l'aspetto è stato controllato su uno screenshot e rispetta lo stile del framework;
- **la mappa dice il vero**: `mappa/mappa.json` ha la funzione nuova, con il suo stato, i suoi scatti e la riga `adesso`, e `./mappa/mappa.ps1` passa. È da lì che l'utente segue e guida il lavoro: gli scatti si guardano, uno per uno, perché mostrino ciò che dicono. «Approvata» lo dice solo lui.
  Per una versione nuova i commit sono due: prima il programma; poi la mappa, che ha bisogno del numero di quel commit. In fondo a `versioni` va
  la riga con numero, commit, che cosa si vede e una schermata di `tests/golden`; nelle funzioni nuove, `da` è quel numero;
- `PIANO.md` dice il nuovo stato;
- il lavoro è in un commit, mandato su GitHub (repository **pubblico**: niente segreti, indirizzi, percorsi personali, nomi di altri progetti) **dopo** aver letto che le verifiche sono passate.

## Una Release

1. `./tests/update.ps1` passa, oltre alle verifiche di sempre.
2. Le novità, in italiano e per chi la usa, in un file di Markdown: un elenco, una riga per cosa. Sono ciò che si legge premendo la versione nuova in alto.
3. **Si compila qui e si firma su GitHub** (`.github/workflows/release.yml`), con la chiave che è un segreto dell'ambiente `release` di questo repository: non sta su
   nessun PC, e nessuno la può rileggere. GitHub non compila, perché Celere è privato. Con il lavoro già su `main` e le verifiche passate:

   ```powershell
   ./celere.ps1 publish -Notes build\novita.md -Unsigned              # l'installer, provato, e il testo da firmare
   git tag v0.43.0; git push origin v0.43.0
   gh release create v0.43.0 --draft --verify-tag --title "Orbit 2 0.43.0" --notes-file build\novita.md build\package\orbit2-0.43.0-setup.exe build\package\orbit2.update.unsigned
   gh workflow run release.yml -f version=0.43.0
   ```

   Il primo passo controlla i file e scrive che cosa ha visto; poi **si ferma finché l'utente non approva**, su GitHub: solo allora firma e pubblica. Approva solo lui.
4. La chiave pubblica è in `app.cmake` (`APP_UPDATE_KEY`). Finché è vuota nessuna copia si aggiorna da sé. **Non si cambia mai:** le copie già installate non
   crederebbero più a nessuno.
