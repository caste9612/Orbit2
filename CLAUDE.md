# Orbit 2

Applicazione costruita su **Celere**. Il framework sta dentro questo repository, nella cartella
`celere`: è un sottomodulo git, fermo sulla versione 0.85.0. Qui c'è solo l'applicazione; del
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
./celere.ps1 golden                        # le schermate sono uguali a quelle approvate (-Update per approvare)
./celere.ps1 preview                       # mostra l'applicazione a chi è alla macchina, senza prendere la tastiera
./celere.ps1 package                       # la cartella da consegnare e lo .zip
./celere.ps1 live                          # quale framework è in uso (live <cartella>: una copia di lavoro; live off: quello registrato)
./celere.ps1 update                        # registra il framework nuovo, verifica, prepara il commit
```

Non aprire la finestra visibile per verificare qualcosa: si guarda uno screenshot.

## Dove sta cosa

```
app.cmake            che cos'è l'applicazione: nome, titolo, versione, icona, file sorgente
main.cpp             l'interfaccia; i calcoli vanno in file loro, elencati in app.cmake
CMakeLists.txt       dov'è il framework e quale versione serve; i test dell'applicazione
celere.ps1           i comandi del framework, per questa applicazione
check.psd1           (facoltativo) un allarme sulla memoria da ferma: @{ PrivateMB = 20 }
tests/               (quando servono) test dei calcoli; tests/golden: schermate approvate e scenes.psd1
build/               ciò che la build produce: non va nel repository
```

## Una modifica è finita quando

- `./celere.ps1 check` passa;
- ciò che riguarda l'aspetto è stato controllato su uno screenshot e rispetta lo stile del framework;
- il lavoro è in un commit.