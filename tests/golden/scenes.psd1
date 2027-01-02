@{ Scenes = @(
    @{ Name = 'lavora'; Args = @('--scene', 'lavora', '--size', '1200x700') }
    @{ Name = 'aspetta'; Args = @('--scene', 'aspetta', '--size', '1200x700') }        # who needs the user: a full plate, in amber
    @{ Name = 'aspetta-2x'; Args = @('--scene', 'aspetta', '--size', '2400x1400', '--scale', '2') }
    @{ Name = 'sei-chat'; Args = @('--scene', 'sei', '--size', '1500x860') }
    @{ Name = 'una-chat'; Args = @('--scene', 'una', '--size', '1500x860') }           # one at a time, the others by name
    @{ Name = 'disponi'; Args = @('--scene', 'sei', '--size', '1500x860', '--click', '1482,56') } # how the chats stand: a drawing for each way
    @{ Name = 'stretta'; Args = @('--scene', 'sei', '--size', '700x500') }
    @{ Name = 'chiudere'; Args = @('--scene', 'aspetta', '--size', '1200x700', '--click', '783,92') } # one that works: it asks
    @{ Name = 'sei-piena'; Args = @('--scene', 'sei', '--size', '1500x860', '--key', 'Ctrl+Shift+N') } # a seventh one: it says why not
    @{ Name = 'menu'; Args = @('--scene', 'sei', '--size', '1500x860', '--click', '1331,18') }
    @{ Name = 'menu-repository'; Args = @('--scene', 'aspetta', '--size', '1200x700', '--right-click', '200,18') }
    @{ Name = 'menu-chat'; Args = @('--scene', 'aspetta', '--size', '1200x700', '--right-click', '290,92') }
    @{ Name = 'rinomina'; Args = @('--scene', 'aspetta', '--size', '1200x700', '--right-click', '290,92', '--key', 'R') }
    @{ Name = 'sposta-chat'; Args = @('--scene', 'aspetta', '--size', '1200x700', '--hold', '290,92,900,185') } # half way: where it would go
    @{ Name = 'sposta-scheda'; Args = @('--scene', 'una', '--size', '1200x700', '--hold', '320,57,590,60') }
    @{ Name = 'sposta-repository'; Args = @('--scene', 'aspetta', '--size', '1200x700', '--hold', '270,20,420,22') }
    @{ Name = 'riprendi'; Args = @('--scene', 'aspetta', '--size', '1200x700', '--key', 'Ctrl+Shift+R') }
    @{ Name = 'riprendi-cerca'; Args = @('--scene', 'aspetta', '--size', '520x460', '--key', 'Ctrl+Shift+R', '--type', 'barra', '--key', 'Down') }
    @{ Name = 'riprendi-frecce'; Args = @('--scene', 'aspetta', '--size', '900x600', '--key', 'Ctrl+Shift+R', '--click', '250,95', '--key', 'Down') } # after a click on nothing the arrows are still of the list
    @{ Name = 'file-nel-testo'; Args = @('--scene', 'aspetta', '--size', '1200x700', '--mouse', '409,286') } # under the pointer: a click opens it
    @{ Name = 'terminale-su'; Args = @('--scene', 'lungo', '--size', '1200x700', '--mouse', '500,300', '--wheel', '12') } # one reads what was before: the way back
    @{ Name = 'terminale-gira'; Args = @('--scene', 'gira', '--size', '1200x700') } # it has the name of what it runs
    @{ Name = 'agenti'; Args = @('--scene', 'agenti', '--size', '1200x700') } # other agents, that say to the terminal how they are
    @{ Name = 'agenti-tutte'; Args = @('--scene', 'agenti-tutte', '--size', '1200x700') } # and are among the chats
    @{ Name = 'comandi'; Args = @('--scene', 'comandi', '--size', '1200x700') } # the commands of a shell, one by one: the one that is being read stays on top
    @{ Name = 'comandi-su'; Args = @('--scene', 'comandi', '--size', '1200x700', '--mouse', '500,400', '--wheel', '6') } # one goes up to read: from one to another
    @{ Name = 'comandi-stretti'; Args = @('--scene', 'comandi', '--size', '620x520', '--mouse', '300,250', '--wheel', '9') } # with little room
    @{ Name = 'terminale-chiudi'; Args = @('--scene', 'gira', '--size', '1200x700', '--click', '1184,92') } # and that would stop: it asks
    @{ Name = 'terminale-grande'; Args = @('--scene', 'lungo', '--size', '1200x700', '--mouse', '500,300', '--wheel', 'Ctrl+4') }
    @{ Name = 'terminale-incolla'; Args = @('--scene', 'lungo', '--size', '1200x700', '--mouse', '900,300', '--drop', 'C:\Windows\Web\Wallpaper\Windows\img0.jpg') } # a picture let go on a chat: where it is
    @{ Name = 'terminale-testo'; Args = @('--scene', 'lungo', '--size', '1200x700', '--key', 'Ctrl+Comma', '--key', 'Down') } # the third of the fonts, seen at once
    @{ Name = 'impostazioni-file'; Args = @('--scene', 'file', '--size', '1200x700', '--click', '500,300', '--key', 'Ctrl+Comma', '--key', 'Down', '--key', 'Ctrl+Plus') } # from a file: its page is in front
    @{ Name = 'impostazioni-basse'; Args = @('--scene', 'file', '--size', '900x420', '--key', 'Ctrl+Comma') }
    @{ Name = 'impostazioni-frecce'; Args = @('--scene', 'file', '--size', '900x600', '--key', 'Ctrl+Comma', '--click', '220,494', '--key', 'Up') } # after a click elsewhere the arrows are still of the list
    @{ Name = 'file-grande'; Args = @('--scene', 'file', '--size', '1200x700', '--mouse', '500,300', '--wheel', 'Ctrl+4') }
    @{ Name = 'repository-vuoto'; Args = @('--scene', 'vuoto', '--size', '1200x700') }
    @{ Name = 'prima-volta'; Args = @('--scene', 'niente', '--size', '1200x700') }
    @{ Name = 'contrasto'; Args = @('--scene', 'aspetta', '--size', '1200x700', '--contrast', 'desert') }
    @{ Name = 'cerca'; Args = @('--scene', 'aspetta', '--size', '1200x700', '--click', '215,57', '--type', 'tema') }
    @{ Name = 'cerca-testo'; Args = @('--scene', 'file', '--size', '1200x700', '--key', 'Ctrl+Shift+F', '--type', 'tema') } # inside the files, and lit in the one that is open
    @{ Name = 'cerca-testo-2x'; Args = @('--scene', 'file', '--size', '2400x1400', '--scale', '2', '--key', 'Ctrl+Shift+F', '--type', 'tema', '--click', '180,528', '--mouse', '1200,1000') } # the lines of one are closed
    @{ Name = 'toccati'; Args = @('--scene', 'tanti', '--size', '900x560') }          # half of the room is for the tree; a name that two files have; what was asked after is not about them
    @{ Name = 'nome-file'; Args = @('--scene', 'aspetta', '--size', '1200x700', '--click', '90,485', '--key', 'F2') } # what comes before the extension is chosen
    @{ Name = 'nome-doppio'; Args = @('--scene', 'aspetta', '--size', '1200x700', '--click', '90,485', '--key', 'F2', '--type', 'main', '--key', 'Enter') }
    @{ Name = 'nuovo-file'; Args = @('--scene', 'aspetta', '--size', '1200x700', '--right-click', '60,365', '--click', '100,403', '--type', 'colori.h') }
    @{ Name = 'leggi'; Args = @('--scene', 'leggi', '--size', '1500x900') } # two chats to be read: one asks at the end of its answer, the other is at work
    @{ Name = 'leggi-sola'; Args = @('--scene', 'leggi', '--size', '1100x900', '--key', 'F11', '--mouse', '700,400', '--wheel', '30') } # one, from its first question
    @{ Name = 'leggi-scrive'; Args = @('--scene', 'leggi', '--size', '1200x700', '--key', 'F11', '--click', '700,634', '--type', 'Sì, ma solo se lo si chiede.', '--key', 'Shift+Enter', '--key', 'Shift+Enter', '--type', 'E prima fammi vedere come viene: due disegni, uno con i numeri che lampeggiano e uno con la barra che cambia colore, sulla barra sottile e su quella alta.') } # an answer of more than one line
    @{ Name = 'persa'; Args = @('--scene', 'persa', '--size', '1200x700') } # a conversation that is not on the disk any more
    @{ Name = 'altrove'; Args = @('--scene', 'altrove', '--size', '1200x700') } # another program is in one of them; and in one that runs here
    @{ Name = 'orbit1'; Args = @('--scene', 'orbit1', '--size', '1200x700') } # what is open in the first Orbit, to be taken here
    @{ Name = 'orbit1-stretto'; Args = @('--scene', 'orbit1', '--size', '520x420') }
    @{ Name = 'caduto'; Args = @('--scene', 'caduto', '--size', '1200x700') } # it has fallen twice in a row: they wait for the user
    @{ Name = 'copia'; Args = @('--scene', 'copia', '--size', '1200x700') } # what was open is of a copy, and it is said
    @{ Name = 'leggi-mandato'; Args = @('--scene', 'leggi', '--size', '1500x900', '--click', '600,834', '--type', 'Sì, ma solo se lo si chiede.', '--key', 'Enter', '--click', '1150,834', '--type', 'E le prove?', '--key', 'Enter') } # sent, and not in the conversation yet: one on its way, one that waits
    @{ Name = 'interrotta'; Args = @('--scene', 'interrotta', '--size', '1200x700') } # its program ended while it worked: it says so, and goes on from there if it is told
    @{ Name = 'interrotta-stretta'; Args = @('--scene', 'interrotta', '--size', '760x560') }
    @{ Name = 'interrotta-leggi'; Args = @('--scene', 'interrotta-leggi', '--size', '1200x700', '--frames', '8') }
    @{ Name = 'interrotta-tutte'; Args = @('--scene', 'interrotta-tutte', '--size', '1200x700') }
    @{ Name = 'leggi-scelta'; Args = @('--scene', 'aspetta', '--size', '1200x700', '--key', 'Ctrl+3', '--key', 'Alt+Right', '--key', 'Ctrl+Shift+D', '--key', 'Alt+Down', '--key', 'Ctrl+Shift+D') } # a choice, and a permission: they are answered in the terminal
    @{ Name = 'da-committare'; Args = @('--scene', 'file', '--size', '1200x700', '--key', 'Ctrl+Shift+K') } # what there is to commit, chat by chat: that of the one in front is ticked, and its name is the message
    @{ Name = 'da-committare-2x'; Args = @('--scene', 'aspetta', '--size', '2400x1400', '--scale', '2', '--key', 'Ctrl+Shift+K', '--mouse', '60,400') }
    @{ Name = 'elimina-file'; Args = @('--scene', 'aspetta', '--size', '1200x700', '--click', '90,485', '--key', 'Delete') }
    @{ Name = 'menu-albero'; Args = @('--scene', 'aspetta', '--size', '1200x800', '--right-click', '90,712') } # where there are no files
    @{ Name = 'menu-file'; Args = @('--scene', 'aspetta', '--size', '1200x700', '--right-click', '100,414') }
    @{ Name = 'bordi'; Args = @('--scene', 'aspetta', '--size', '1200x700', '--drag', '799,300,700,300', '--drag', '1000,387,1000,470', '--drag', '265,400,327,400') } # moved by hand
    @{ Name = 'appunti'; Args = @('--scene', 'appunti', '--size', '1500x860') }       # the piece that would go, on a ground of the repository's color
    @{ Name = 'appunti-2x'; Args = @('--scene', 'appunti', '--size', '2400x1400', '--scale', '2') }
    @{ Name = 'appunti-selezione'; Args = @('--scene', 'appunti', '--size', '1200x700', '--key', 'Shift+End') } # only what is selected
    @{ Name = 'appunti-stretti'; Args = @('--scene', 'appunti', '--size', '600x500') } # no room for both: the chats are behind
    @{ Name = 'appunti-lasciato'; Args = @('--scene', 'appunti', '--size', '1200x700', '--mouse', '600,477', '--drop', 'app.cmake', '--frames', '6') } # a file dropped on the notes: its name, where the pointer is
    @{ Name = 'trascina-chat'; Args = @('--scene', 'aspetta', '--size', '1200x700', '--hold', '100,414,900,500') } # a file of the tree, half way to a chat
    @{ Name = 'trascina-appunti'; Args = @('--scene', 'appunti', '--size', '1200x700', '--drag', '100,414,560,357', '--hold', '100,462,520,477') } # one is in the notes, another half way
    @{ Name = 'file'; Args = @('--scene', 'file', '--size', '1500x860') }
    @{ Name = 'file-affiancate'; Args = @('--scene', 'file', '--size', '1500x860', '--key', 'Ctrl+Shift+L') } # all beside, and the file gives them room
    @{ Name = 'shelf'; Args = @('--scene', 'shelf', '--size', '1200x700') } # what is not worked at, at the foot of the files: how many, and what has changed in there
    @{ Name = 'shelf-aperto'; Args = @('--scene', 'shelf', '--size', '1200x700', '--click', '90,657', '--wait', '200') } # in groups; those that are alike are one row
    @{ Name = 'shelf-uguali'; Args = @('--scene', 'shelf', '--size', '1200x700', '--click', '90,657', '--wait', '200', '--click', '60,587', '--wait', '200') } # each of them, with where it is
    @{ Name = 'shelf-menu'; Args = @('--scene', 'shelf', '--size', '1200x700', '--click', '90,657', '--wait', '200', '--right-click', '70,515', '--wait', '200', '--key', 'G') }
    @{ Name = 'shelf-gruppo'; Args = @('--scene', 'shelf', '--size', '1200x700', '--click', '90,657', '--wait', '200', '--right-click', '70,515', '--wait', '200', '--key', 'G', '--wait', '300', '--key', 'N', '--wait', '400', '--type', 'Agenti & co') } # a new one is written where it will be
    @{ Name = 'shelf-trascina'; Args = @('--scene', 'shelf', '--size', '1200x700', '--click', '90,657', '--wait', '200', '--hold', '70,491,90,611', '--wait', '200') } # over a row: its group takes it
    @{ Name = 'shelf-torna'; Args = @('--scene', 'shelf', '--size', '1200x700', '--click', '90,657', '--wait', '200', '--hold', '70,491,120,330', '--wait', '200') } # back among the files
    @{ Name = 'shelf-2x'; Args = @('--scene', 'shelf', '--size', '2400x1400', '--scale', '2', '--click', '180,1314', '--wait', '200') }
    @{ Name = 'codice'; Args = @('--scene', 'file', '--size', '1500x860', '--key', 'F11') } # one chat: the text has the room, and its colours are seen
    @{ Name = 'file-tre-colonne'; Args = @('--scene', 'file', '--size', '870x560') } # the explorer gives way, and the chats are still there
    @{ Name = 'file-cerca'; Args = @('--scene', 'file', '--size', '1200x700', '--click', '500,300', '--key', 'Ctrl+F', '--type', 'tema', '--key', 'Enter') }
    @{ Name = 'file-cerca-stretto'; Args = @('--scene', 'file', '--size', '640x500', '--click', '200,300', '--key', 'Ctrl+F', '--type', 'niente') }
    @{ Name = 'appunti-cerca'; Args = @('--scene', 'appunti', '--size', '1200x700', '--key', 'Ctrl+F', '--type', 'barra') }
    @{ Name = 'file-sostituisce'; Args = @('--scene', 'file', '--size', '1200x700', '--click', '500,300', '--key', 'Ctrl+H', '--type', 'tema', '--key', 'Tab', '--type', 'aspetto') } # what is looked for, and what takes its place
    @{ Name = 'file-sostituisce-stretto'; Args = @('--scene', 'file', '--size', '640x500', '--click', '200,300', '--key', 'Ctrl+H', '--type', 'Tema', '--click', '304,124') } # capital letters told apart
    @{ Name = 'file-riga'; Args = @('--scene', 'file', '--size', '1200x700', '--click', '500,300', '--key', 'Ctrl+G', '--type', '12') } # the text is there while the number is written
    @{ Name = 'testo-menu'; Args = @('--scene', 'file', '--size', '1200x700', '--right-click', '700,300') }
    @{ Name = 'righe-a-capo'; Args = @('--scene', 'file', '--size', '1000x700', '--click', '600,158', '--key', 'Alt+Z') } # the long lines of the code go on in the row below
    @{ Name = 'testo-commento'; Args = @('--scene', 'file', '--size', '1200x700', '--click', '700,158', '--key', 'Shift+Down', '--key', 'Shift+Down', '--key', 'Ctrl+Slash') } # lines that become a comment, and the bracket beside the caret
    @{ Name = 'rientro'; Args = @('--scene', 'file', '--size', '1200x700', '--click', '700,158', '--key', 'End', '--key', 'Enter', '--type', 'prova(', '--key', 'Enter', '--type', 'uno,', '--key', 'Enter', '--type', ')') } # it goes in and comes back by itself
    @{ Name = 'rientro-elenco'; Args = @('--scene', 'appunti', '--size', '1200x700', '--click', '600,477', '--key', 'End', '--key', 'Enter', '--type', 'una voce molto lunga, che va a capo e resta sotto il suo testo invece di tornare al margine', '--key', 'Enter', '--type', 'figlia', '--key', 'Tab', '--key', 'Enter', '--type', 'altra figlia') } # a list goes on, and its rows hang under their text
    @{ Name = 'file-modifiche'; Args = @('--scene', 'file', '--size', '1200x700', '--click', '700,158', '--key', 'F7', '--key', 'F7') } # from one change to the next
    @{ Name = 'razor'; Args = @('--scene', 'razor', '--size', '1500x860') }          # two languages in one file
    @{ Name = 'pagina'; Args = @('--scene', 'pagina', '--size', '1500x860') }        # a Markdown, to be read: what has changed has a bar beside it
    @{ Name = 'pagina-cerca'; Args = @('--scene', 'pagina', '--size', '1200x700', '--click', '700,300', '--key', 'Ctrl+F', '--type', 'volume', '--key', 'Enter') } # searched as it is read
    @{ Name = 'pagina-testo'; Args = @('--scene', 'pagina', '--size', '1200x700', '--click', '700,300', '--key', 'Ctrl+Shift+V') } # and written in
    @{ Name = 'pagina-menu'; Args = @('--scene', 'pagina', '--size', '870x560', '--right-click', '500,150') } # with little room
    @{ Name = 'disegno'; Args = @('--scene', 'disegno', '--size', '1200x700', '--frames', '12') }     # an SVG is looked at too: black, it has a light page under it
    @{ Name = 'html'; Args = @('--scene', 'html', '--size', '1200x700', '--frames', '12') }     # an HTML, as the browser of Windows shows it (what it drew once: temi.html)
    @{ Name = 'html-indica'; Args = @('--scene', 'indica', '--size', '1200x700', '--frames', '12') } # a piece of it is pointed at
    @{ Name = 'html-ritocca'; Args = @('--scene', 'ritocca', '--size', '1200x700', '--frames', '12') } # and a text of it is changed where it is
    @{ Name = 'html-sito'; Args = @('--scene', 'sito', '--size', '1200x700', '--frames', '12') } # a site of this computer, that is being made
    @{ Name = 'immagine'; Args = @('--scene', 'immagine', '--size', '1200x700', '--frames', '6') }    # a file that is not a text, and is looked at
    @{ Name = 'scheda-menu'; Args = @('--scene', 'immagine', '--size', '1100x460', '--right-click', '480,56', '--frames', '6') } # what can be done with a file that is open
    @{ Name = 'schede-strette'; Args = @('--scene', 'immagine', '--size', '640x420', '--frames', '6') } # where there is no room for the names, the one in front has its own
    @{ Name = 'file-contrasto'; Args = @('--scene', 'file', '--size', '1200x700', '--contrast', 'desert') }
    @{ Name = 'file-scontro'; Args = @('--scene', 'scontro', '--size', '1200x700') }   # changed here and by another program
    @{ Name = 'esegue'; Args = @('--scene', 'esegue', '--size', '1500x860') }         # what each is at, and for how long
    @{ Name = 'esegue-una'; Args = @('--scene', 'esegue', '--size', '1000x560', '--key', 'F11') }
    @{ Name = 'prove'; Args = @('--scene', 'prove', '--size', '1500x620') }           # how what each chat has done went, when it tried it last
    @{ Name = 'prove-quando'; Args = @('--scene', 'prove', '--size', '1500x620', '--mouse', '1454,334', '--frames', '60') } # which command it was, and when
    @{ Name = 'esegue-tutte'; Args = @('--scene', 'esegue', '--size', '1200x560', '--key', 'Ctrl+Shift+A') }
    @{ Name = 'tutte'; Args = @('--scene', 'tutte', '--size', '1500x860') }           # every chat of every repository, who waits first
    @{ Name = 'aspetto'; Args = @('--scene', 'lavora', '--size', '1200x700', '--key', 'Ctrl+Comma', '--key', 'Ctrl+Tab') } # the sets that are ready, and the small window in which one clicks what to colour
    @{ Name = 'aspetto-mio'; Args = @('--scene', 'lavora', '--size', '1200x700', '--key', 'Ctrl+Comma', '--key', 'Ctrl+Tab', '--click', '300,305', '--click', '836,372') } # the bars of another colour: there is one of one's own, and the whole window has it
    @{ Name = 'aspetto-illeggibile'; Args = @('--scene', 'lavora', '--size', '900x420', '--key', 'Ctrl+Comma', '--key', 'Ctrl+Tab', '--click', '725,228', '--key', 'Ctrl+A', '--type', 'dcdce0') } # a ground as light as the words: it is said
    @{ Name = 'tema-visual-studio'; Args = @('--scene', 'file', '--size', '1200x700', '--theme', 'visual-studio') }
    @{ Name = 'tema-notte'; Args = @('--scene', 'file', '--size', '1200x700', '--theme', 'night') }
    @{ Name = 'tema-bosco'; Args = @('--scene', 'file', '--size', '1200x700', '--theme', 'wood') }
    @{ Name = 'tema-chiaro'; Args = @('--scene', 'file', '--size', '1200x700', '--theme', 'light') }
    @{ Name = 'tema-chiaro-git'; Args = @('--scene', 'git', '--size', '1500x860', '--theme', 'light') }
    @{ Name = 'tema-chiaro-tutte'; Args = @('--scene', 'tutte', '--size', '1200x700', '--theme', 'light') }
    @{ Name = 'tema-chiaro-leggi'; Args = @('--scene', 'leggi', '--size', '1500x900', '--theme', 'light') }
    @{ Name = 'cursore'; Args = @('--scene', 'lavora', '--size', '1200x700', '--key', 'Ctrl+Comma', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab') } # the ways that are ready, each thing of them, and a field where to try it
    @{ Name = 'cursore-mio'; Args = @('--scene', 'lavora', '--size', '900x420', '--key', 'Ctrl+Comma', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab', '--click', '440,235') } # another shape, with little room
    @{ Name = 'cursore-scrive'; Args = @('--replay', 'tests/golden/cursore.txt', '--moment', '2.42') } # the letters just written are still warm
    @{ Name = 'cursore-salta'; Args = @('--replay', 'tests/golden/cursore.txt', '--moment', '3.24') } # half way of a jump, with its arc
    @{ Name = 'tasti'; Args = @('--scene', 'lavora', '--size', '1200x700', '--key', 'Ctrl+Comma', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab') } # every command with its keys
    @{ Name = 'tasti-nuovi'; Args = @('--scene', 'lavora', '--size', '1200x700', '--key', 'Ctrl+Comma', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab', '--key', 'Down', '--key', 'Enter', '--key', 'Ctrl+C') } # the new ones are waited for; these cannot be
    @{ Name = 'tasti-scambio'; Args = @('--scene', 'lavora', '--size', '1200x700', '--key', 'Ctrl+Comma', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab', '--key', 'Enter', '--key', 'Ctrl+Shift+G', '--key', 'Enter') } # they were of another: swapped. And asked again: the way back
    @{ Name = 'tasti-cerca'; Args = @('--scene', 'lavora', '--size', '700x420', '--key', 'Ctrl+Comma', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Shift+G') } # found by its keys
    @{ Name = 'avvisi'; Args = @('--scene', 'lavora', '--size', '1200x700', '--key', 'Ctrl+Comma', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab') } # what is told, and where
    @{ Name = 'avvisi-spenti'; Args = @('--scene', 'lavora', '--size', '900x420', '--key', 'Ctrl+Comma', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab', '--click', '604,344') } # nothing for an hour: it is in the bar too
    @{ Name = 'avviso'; Args = @('--scene', 'avviso', '--size', '1200x700', '--wait', '1700') } # a chat of another repository waits
    @{ Name = 'nuova'; Args = @('--scene', 'nuova', '--size', '1200x700', '--click', '868,19') } # a new version, while somebody works
    @{ Name = 'nuova-dopo'; Args = @('--scene', 'nuova-dopo', '--size', '1200x700', '--key', 'Ctrl+Comma', '--key', 'Ctrl+Shift+Tab') } # put off until they have finished
    @{ Name = 'scarica'; Args = @('--scene', 'scarica', '--size', '1200x700', '--key', 'Ctrl+Comma', '--key', 'Ctrl+Shift+Tab') }
    @{ Name = 'non-scarica'; Args = @('--scene', 'non-scarica', '--size', '1200x700', '--key', 'Ctrl+Comma', '--key', 'Ctrl+Shift+Tab') }
    @{ Name = 'tutte-2x'; Args = @('--scene', 'tutte', '--size', '2400x1400', '--scale', '2') }
    @{ Name = 'tutte-strette'; Args = @('--scene', 'tutte', '--size', '700x500') }
    @{ Name = 'tutte-frecce'; Args = @('--scene', 'tutte', '--size', '1200x700', '--key', 'Down', '--key', 'Down') } # from one to the next with the arrows
    @{ Name = 'avviato'; Args = @('--scene', 'avviato', '--size', '1500x860') }        # a command that goes, and one that went well
    @{ Name = 'avviato-stretto'; Args = @('--scene', 'avviato', '--size', '700x520') }  # in the bar only its sign
    @{ Name = 'fallito'; Args = @('--scene', 'fallito', '--size', '1300x700') }        # one that ended badly, and who can be told
    @{ Name = 'fallito-lista'; Args = @('--scene', 'fallito', '--size', '1300x700', '--click', '1098,19') } # what can be started
    @{ Name = 'fallito-configura'; Args = @('--scene', 'fallito', '--size', '1300x700', '--click', '1098,19', '--click', '1000,254') }
    @{ Name = 'vuoto-configura'; Args = @('--scene', 'vuoto', '--size', '1000x560', '--key', 'Ctrl+F5') } # nothing to start yet
    @{ Name = 'molte'; Args = @('--scene', 'molte', '--size', '1300x400') }           # their names share the room, that in front has its own
    @{ Name = 'molte-strette'; Args = @('--scene', 'molte', '--size', '1000x400') }   # not even the first letters are left: the colors
    @{ Name = 'file-revert'; Args = @('--scene', 'file', '--size', '1200x700', '--mouse', '450,181') } # on the lines that changed together: the button that puts them back
    @{ Name = 'file-rimesso'; Args = @('--scene', 'file', '--size', '1200x700', '--key', 'Ctrl+Shift+K', '--click', '100,150', '--mouse', '450,350', '--click', '655,356') } # done, with the notice to go back
    @{ Name = 'git'; Args = @('--scene', 'git', '--size', '1500x860') } # the history: what is not in a commit yet, the branches, the days
    @{ Name = 'git-2x'; Args = @('--scene', 'git', '--size', '3000x1720', '--scale', '2') }
    @{ Name = 'git-commit'; Args = @('--scene', 'commit', '--size', '1500x860') } # one chosen: the explorer has its words and its files only
    @{ Name = 'git-file'; Args = @('--scene', 'git', '--size', '1500x860', '--click', '100,150') } # a file of those to commit, over the history: what goes away too, and the way back
    @{ Name = 'git-finestrella'; Args = @('--scene', 'git', '--size', '800x600') } # no panel on the left: its own way out
    @{ Name = 'git-giorno'; Args = @('--scene', 'git', '--size', '1500x860', '--click', '385,456') } # a day chosen: the files of that day
    @{ Name = 'git-merge'; Args = @('--scene', 'git', '--size', '1500x860', '--click', '500,518', '--wait', '600', '--mouse', '500,552') } # a merge opened, and the line of the one under the pointer alone
    @{ Name = 'git-menu'; Args = @('--scene', 'git', '--size', '1500x860', '--right-click', '500,288') } # what can be done with the last commit
    @{ Name = 'git-cerca'; Args = @('--scene', 'git', '--size', '1500x860', '--click', '730,63', '--type', 'barra') }
    @{ Name = 'git-mappa'; Args = @('--scene', 'git', '--size', '1500x860', '--click', '390,63') }
    @{ Name = 'git-stretta'; Args = @('--scene', 'git', '--size', '1080x760') } # narrow: the numbers go before the words
    @{ Name = 'fuori'; Args = @('--scene', 'fuori', '--size', '1200x700') } # two chats in windows of their own: their names stay in the bar
    @{ Name = 'fuori-tutte'; Args = @('--scene', 'fuori-tutte', '--size', '1200x700') }
    @{ Name = 'fuori-finestra'; Args = @('--scene', 'fuori', '--size', '1200x700', '--window', '2') } # one of those windows
    @{ Name = 'fuori-riga'; Args = @('--scene', 'fuori', '--size', '1200x700', '--window', '1') } # one reduced to a row
    @{ Name = 'fuori-riga-vicino'; Args = @('--scene', 'fuori', '--size', '1200x700', '--window', '1', '--mouse', '100,30') } # under the pointer: the way back
    @{ Name = 'fuori-rimessa'; Args = @('--scene', 'fuori', '--size', '1200x700', '--hold', '530,56,760,400') } # its name put among the chats: it comes back there
    @{ Name = 'fuori-sopra'; Args = @('--scene', 'fuori', '--size', '1200x700', '--hold-window', '2,560,60') } # its window held over the bar of the names: it would go there
    @{ Name = 'fuori-lasciata'; Args = @('--scene', 'fuori', '--size', '1200x700', '--drop-window', '2,560,60') } # and let go
    @{ Name = 'fuori-menu'; Args = @('--scene', 'fuori', '--size', '1200x700', '--right-click', '530,56') }
) }
