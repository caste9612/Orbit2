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
`docs/scoperte.md`; ciò che al framework manca e che qui si risolve da sé, in "Cosa non c'è
ancora" di `docs/architettura.md` (`celere/docs/agenti.md` dice come).

Ciò che manca al framework si aggiunge **nel framework**, con i suoi test e i suoi documenti, non
qui. Ci si lavora nella copia di lavoro del suo repository, e intanto questa applicazione si
costruisce da quella: `./celere.ps1 live <cartella del framework>` (ogni comando dice poi quale
framework ha usato; `./celere.ps1 live off` torna a quello registrato). Finito il lavoro là
(la sua verifica `scripts/check.ps1`, commit, push), `./celere.ps1 update` registra qui quel
commit, rifà la verifica dell'applicazione e prepara `celere` per il commit. **Un commit di questa
applicazione si fa dopo `update`**, quando `./celere.ps1 check` non dice più di aver usato un
framework diverso da quello registrato. Qui sta ciò che è di questa applicazione soltanto.

## Comandi

Dalla cartella dell'applicazione:

```powershell
./celere.ps1 build                         # build di debug
./celere.ps1 build release -Test           # build release + i test dell'applicazione
./celere.ps1 build -Shot build/shot.png    # screenshot fuori schermo, nessuna finestra
./celere.ps1 build -Dump build/ui.txt      # elenco testuale dell'interfaccia
./celere.ps1 build release -Run            # avvia l'applicazione
./celere.ps1 check                         # tutte le verifiche: una modifica è finita quando passa
./celere.ps1 footprint                     # avvio, CPU da ferma, memoria, dimensione
./celere.ps1 measure                       # il tempo dei frame negli scenari di tests\scenarios.psd1, contro le loro soglie
./celere.ps1 access tree                   # ciò che il programma che gira mostra a un lettore di schermo; do ... lo pilota
./mappa/mappa.ps1                          # la mappa: tutte le funzioni con i loro scatti, in build\mappa\index.html (-Show la apre, -Check guarda solo che non manchi niente)
./celere.ps1 golden                        # le schermate sono uguali a quelle approvate (-Update per approvare)
python tests/random/hands.py               # sei mani a caso per un minuto e mezzo, con il controllore della memoria: dopo `build asan`, quando il nucleo è cambiato
./celere.ps1 preview                       # mostra l'applicazione a chi è alla macchina, senza prendere la tastiera
./celere.ps1 package                       # la cartella da consegnare e lo .zip
./celere.ps1 live                          # quale framework è in uso (live <cartella>: una copia di lavoro; live off: quello registrato)
./celere.ps1 update                        # registra il framework nuovo, verifica, prepara il commit
```

Non aprire la finestra visibile per verificare qualcosa: si guarda uno screenshot.

## Regole di questo progetto, in più di quelle del framework

- **Si va a passi.** A ogni passo l'utente lo prova e dice che cosa cambiare; le domande si fanno a scelta multipla.
- **Le novità di aspetto si mostrano con poche figure ferme**, su forme già note, senza niente che chieda una
  legenda. La base sono le sei figure della tavola 32 (fuori dal repository, in `Celere/design`).
- **Mai avviare `claude` in una prova:** consuma. C'è `tests/fake-claude.ps1`, con una `CLAUDE_CONFIG_DIR` fatta apposta.
- **Le chat aperte sono lavoro dell'utente.** `preview` chiude la finestra aperta prima, e con lei le chat che
  ci girano dentro: non si rilancia senza chiederlo, se sono accese.
- **Dei file di Claude si legge solo ciò che serve:** `sessions/<processo>.json` e, delle chat aperte, l'ultimo turno
  della conversazione (che cosa è stato chiesto, che cosa ha detto o domandato, quali file). Delle altre conversazioni dello stesso repository
  il nome e l'ultima richiesta, e solo quando l'utente apre «Riprendi una chat». Niente ne esce né si salva. I file `.key` accanto e le
  credenziali non si aprono mai.
- **Un file dell'utente non si copre mai senza che lo dica:** ciò che si salva da sé passa per `document_save(d, true)`, e ciò che non
  si può salvare va da parte (`settle` in `sheets.cpp`). `e2e.ps1` lo prova (`-Round writes`).
- **L'ambra vuol dire una cosa sola: ti aspetta.** Una chat che lavora ha il colore del suo repository
  (`repo_color`), ciò che è nuovo il verde, ciò che è tolto il rosso: sono dati, non decorazione.
- **Le misure si chiedono alla finestra** (`window_room`), non al fotogramma di prima: un terminale a cui si dicono due
  dimensioni ridisegna tutto.

## Dove sta cosa

```
app.cmake              che cos'è l'applicazione: nome, titolo, versione, icona, file sorgente
src/main.cpp           l'interfaccia: la barra con i repository, le chat, le domande
src/chats.*            i repository aperti e le loro chat: avvio, stato, ripresa, ciò che si salva
src/claude_files.*     che cosa si legge dei file di Claude Code (solo testo: si prova senza finestra)
src/talk.*             l'ultimo turno di una conversazione: la richiesta, i file, che cosa ha detto e se domanda qualcosa (solo testo)
src/home.*             tutte le chat in una lista, prima chi aspetta
src/resume.*           le conversazioni vecchie di un repository, per riprenderne una
src/lettering.*        le impostazioni: carattere e grandezza del testo dei terminali, e di file e appunti
assets/                l'icona, e lo script che la disegna: lo stesso segno sta in testa alla finestra (orbit_sign, src/signs.cpp)
src/paste.*            ciò che si incolla e non è testo: file, immagini
src/files.*            i file di un repository: cartelle, git, ciò che si accende, la ricerca per nome
src/tree_work.*        ciò che si chiede dall'albero: un file nuovo, un altro nome, il Cestino; le schede aperte lo seguono
src/disk.*             lo stesso, sul disco: non copre mai niente (si prova senza finestra)
src/inside.*           la ricerca dentro i file: git grep, e ciò che risponde (si prova senza finestra)
src/found.*            ciò che ha trovato, nel pannello dell'explorer
src/find.*             la ricerca nel file aperto e negli appunti
src/git_start.*        git, avviato in una cartella
src/git_news.*         ciò che dice git, letto (solo testo)
src/days.*             che cosa è cambiato, giorno per giorno: la storia di git, letta (solo testo)
src/git_log.*          i commit, chiesti a git quando l'ultimo è un altro
src/explorer.*         il pannello a sinistra: i file, o quelli del giorno scelto
src/beside.*           il pannello in mezzo: gli appunti, i giorni e i file aperti
src/days_page.*        la pagina dei giorni
src/clock.*            che ora è, e come si dice; nelle fotografie sta ferma
src/sheets.*           i fogli di un repository: aprire, salvare, seguire chi altro li scrive, le righe cambiate
src/notes.*            quale pezzo degli appunti va alla chat (solo testo)
src/signs.*            i segni, uguali dappertutto: colori, targa, chi lavora, tipo di file
src/arranging.*        il disegno in alto e la scelta di come stanno le chat di un repository
src/layout.*           quante colonne di chat, quante in ognuna, e quale sta accanto a quale
src/session.*          ciò che era aperto, come testo
src/scene.*            stati inventati, per le fotografie
mappa/                 la mappa del lavoro: mappa.json dice le funzioni, il loro stato e i loro scatti; mappa.ps1 li scatta e controlla; pagina.html li mostra
tests/                 i test; e2e.ps1, il giro intero con il finto Claude (in debug, dove sono le asserzioni); golden, le schermate approvate
```

Ciò che era aperto sta in `%LOCALAPPDATA%\orbit2\session.txt`; gli appunti, e ciò che non si è potuto salvare, in `notes` lì accanto.

## Una modifica è finita quando

- `./celere.ps1 check` e `./tests/e2e.ps1` passano;
- ciò che riguarda l'aspetto è stato controllato su uno screenshot e rispetta lo stile del framework;
- **la mappa dice il vero**: `mappa/mappa.json` ha la funzione nuova, con il suo stato, i suoi scatti e la riga `adesso`, e `./mappa/mappa.ps1` passa. È da lì che l'utente segue e guida il lavoro: gli scatti si guardano, uno per uno, perché mostrino ciò che dicono;
- il lavoro è in un commit.