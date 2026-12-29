# Orbit 2

I repository a cui si lavora e, in ognuno, le chat di Claude Code affiancate: chi lavora, chi ti aspetta e che cosa
chiede, quali file sta toccando. In mezzo, lo Scratchpad per preparare i prompt, che cosa è cambiato giorno per giorno e i
file da guardare o correggere. È
un'applicazione nativa per Windows 11, scritta in C++.

**Si installa** dall'ultima [Release](https://github.com/caste9612/Orbit2/releases/latest): il file che finisce con `-setup.exe`, per l'utente che lo
avvia, senza diritti di amministratore. Poi si aggiorna da sé. Il programma non è firmato con un certificato: la prima volta Windows può dire di non
conoscerlo, e si va avanti da «Ulteriori informazioni». Serve [Claude Code](https://claude.com/claude-code) già installato.

![La finestra di Orbit 2](tests/golden/aspetta.png)

## Compilarla

È costruita su Celere, un framework che sta nella cartella `celere` (un sottomodulo git, fermo su una versione precisa).
**Celere è in un repository privato: da fuori il codice di Orbit 2 si legge, ma non si compila.** Per chi vi ha accesso:

```powershell
git clone --recurse-submodules https://github.com/caste9612/Orbit2.git   # con il framework
./celere.ps1 preview                                              # la compila e la mostra (chiude quella mostrata prima, e le sue chat)
./celere.ps1 check                                                # tutte le verifiche
./mappa/mappa.ps1 -Show                                           # tutte le funzioni, con i loro scatti e il loro stato
```

Serve Visual Studio con gli strumenti per il C++ (lo trova `celere.ps1`). Chi ha clonato senza
`--recurse-submodules`: `git submodule update --init`.

## Passare a un framework più nuovo

```powershell
./celere.ps1 update <commit>          # a quel commit del framework (senza, va all'ultima etichetta, che è vecchia)
git commit -m "Celere 0.103.1"        # celere/docs/novita.md dice che cosa è cambiato
```

`update` sposta il sottomodulo, rifà `./celere.ps1 check` e, se passa, prepara il commit. Se
cambia il primo numero della versione, la build si ferma e rimanda a `celere/docs/novita.md`, che
dice che cosa aggiornare; poi si alza il numero in `celere_requires` (`CMakeLists.txt`).

## Lavorare insieme all'applicazione e al framework

Ciò che manca al framework si aggiunge nel framework, nella copia di lavoro del suo repository.
Intanto l'applicazione si costruisce da quella copia, senza aspettare che il lavoro sia in un commit:

```powershell
./celere.ps1 live <cartella di Celere>  # da qui in poi ogni comando usa quella copia, e lo dice
./celere.ps1 live off                 # a lavoro finito là (commit e push): di nuovo il framework registrato
./celere.ps1 update <commit>          # ...che diventa quel commit
```

Dove sta la copia è scritto in `celere.local`, che non va nel repository.