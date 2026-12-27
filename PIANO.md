# Piano di Orbit 2

## Che cosa deve essere

L'Orbit di oggi, con in più ciò che manca per capire che cosa fa un agente: quali file crea e cambia, quando ha bisogno
di te, come cambia il repository. Scelto con l'utente il 26 e 27 dicembre 2026.

| Scelta | Che cosa |
|---|---|
| Forma | Quella dell'Orbit di oggi: repository in alto, file a sinistra, chat a destra |
| Che cosa si osserva | I fatti (file, stato, commit), non l'elenco delle azioni che scorre |
| La chat | Prima il terminale vero; poi una vista a messaggi, con un tasto per passare dall'una all'altra |
| Gli appunti | Uno per repository, salvati fuori dalla sua cartella |
| L'explorer (tavola 33, 27 dicembre) | **A colori e vivo**: un segno colorato per tipo di file, righe aggiunte e tolte accanto al nome e, in cima, chat per chat, i file che stanno toccando adesso |
| Il terminale (27 dicembre) | I file nominati si cliccano, i bordi tra le chat si trascinano, selezionare copia. L'aspetto è da scegliere: i primi tre disegni erano «troppo anonimi» |
| Resta nell'Orbit di oggi | Le soluzioni .NET e i documenti HTML |

## I passi

| | Passo | Stato |
|---|---|---|
| 1 | Repository e chat affiancate, nel terminale; chi lavora e chi ti aspetta; riprendono alla riapertura | ◐ fatto, da provare con l'utente |
| 2 | L'albero dei file: ciò che una chat crea o cambia si accende | ☐ |
| 3 | L'editor: gli appunti per i prompt, con «Manda alla chat»; vedere un file con le righe cambiate | ☐ |
| 4 | Tutte le chat in una lista, prima chi ti aspetta; riprendere una chat vecchia | ☐ |
| 5 | Come cambia il repository: un giorno, e l'albero dice che cosa | ☐ |
| 6 | La vista a messaggi | ☐ |
| 7 | Git: modifiche, commit, storia | ☐ |

## Come fa a sapere che cosa fa una chat

Claude Code tiene, per ogni chat che gira, un file con il suo stato (`sessions/<processo>.json`). Orbit conosce il processo
perché l'ha avviato lui, e Windows lo avvisa quando il file cambia: niente controlli a intervalli.

| Il file dice | Orbit mostra |
|---|---|
| `busy`, `shell` (turno finito, un comando continua) | lavora |
| `idle` dopo aver lavorato, e nessuno l'ha guardata | ti aspetta |
| `idle` | niente |
| altro | ti aspetta |

Non è un'interfaccia dichiarata da Claude Code: se cambia, le chat restano e lo stato sparisce. Il significato di `shell` è
dedotto da ciò che si vede, non da un documento.

## Che cosa chiede al framework

| Che cosa | Dove |
|---|---|
| Il numero del processo di un terminale | 0.86.0 |
| PowerShell 7 del Microsoft Store non partiva in una console | corretto nella 0.86.0 |
| Un'icona per il terminale | da proporre |
| Le virgolette dentro un argomento (`\"`) non sono lette | da correggere |
| Sorvegliare una cartella con le sottocartelle | per il passo 2 |

## Limiti di oggi

- Sei chat per repository, sedici repository, 48 chat in tutto.
- Le chat affiancate hanno la stessa larghezza: non si trascinano i bordi.
- Chiudendo Orbit le chat si fermano; riaprendolo riprendono la conversazione, quando il loro repository è davanti.
