# Orbit 2

I repository a cui si lavora e, in ognuno, le chat di Claude Code affiancate: chi lavora, chi ti aspetta e che cosa
chiede, quali file sta toccando. In mezzo, gli appunti per preparare i prompt, che cosa è cambiato giorno per giorno e i
file da guardare o correggere. È
un'applicazione per Windows costruita su Celere, che questo repository tiene dentro di sé nella
cartella `celere` (un sottomodulo git, fermo su una versione precisa).

```powershell
git clone --recurse-submodules <indirizzo di questo repository>   # con il framework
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
./celere.ps1 live D:\Progetti\Github\Celere  # da qui in poi ogni comando usa quella copia, e lo dice
./celere.ps1 live off                 # a lavoro finito là (commit e push): di nuovo il framework registrato
./celere.ps1 update <commit>          # ...che diventa quel commit
```

Dove sta la copia è scritto in `celere.local`, che non va nel repository.