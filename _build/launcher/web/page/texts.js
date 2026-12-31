// The page's texts, in the launcher's five languages. The launcher's own is in <html lang> (web/server.cpp); a text that
// counts has two forms, for one and for several. {name} is replaced by a value.
"use strict";

const Texts = (() => {
  const LANGUAGES = ["en", "de", "es", "fr", "it"];
  const ALL = {
    // The pages
    "nav.label": { en: "Pages", de: "Seiten", es: "Páginas", fr: "Pages", it: "Pagine" },
    "game": { en: "Game", de: "Spiel", es: "Partida", fr: "Partie", it: "Partita" },
    "songs": { en: "Songs", de: "Songs", es: "Canciones", fr: "Chansons", it: "Canzoni" },
    "queue": { en: "Queue", de: "Warteschlange", es: "Cola", fr: "File d'attente", it: "Coda" },
    "queue.short": { en: "Queue", de: "Schlange", es: "Cola", fr: "File", it: "Coda" },
    "profiles": { en: "Profiles", de: "Profile", es: "Perfiles", fr: "Profils", it: "Profili" },
    "cancel": { en: "Cancel", de: "Abbrechen", es: "Cancelar", fr: "Annuler", it: "Annulla" },

    // Instruments, difficulties
    "part.guitar": { en: "Guitar", de: "Gitarre", es: "Guitarra", fr: "Guitare", it: "Chitarra" },
    "part.bass": { en: "Bass", de: "Bass", es: "Bajo", fr: "Basse", it: "Basso" },
    "part.drums": { en: "Drums", de: "Schlagzeug", es: "Batería", fr: "Batterie", it: "Batteria" },
    "part.vocals": { en: "Vocals", de: "Gesang", es: "Voz", fr: "Chant", it: "Voce" },
    "short.guitar": { en: "Gtr", de: "Git", es: "Gui", fr: "Gui", it: "Chi" },
    "short.bass": { en: "Bas", de: "Bas", es: "Baj", fr: "Bas", it: "Bas" },
    "short.drums": { en: "Drm", de: "Sch", es: "Bat", fr: "Bat", it: "Bat" },
    "short.vocals": { en: "Voc", de: "Ges", es: "Voz", fr: "Cht", it: "Voc" },
    "level.easy": { en: "Easy", de: "Leicht", es: "Fácil", fr: "Facile", it: "Facile" },
    "level.medium": { en: "Medium", de: "Mittel", es: "Medio", fr: "Moyen", it: "Medio" },
    "level.hard": { en: "Hard", de: "Schwer", es: "Difícil", fr: "Difficile", it: "Difficile" },
    "level.expert": { en: "Expert", de: "Experte", es: "Experto", fr: "Expert", it: "Esperto" },
    "instrument": { en: "Instrument", de: "Instrument", es: "Instrumento", fr: "Instrument", it: "Strumento" },
    "difficulty": { en: "Difficulty", de: "Schwierigkeit", es: "Dificultad", fr: "Difficulté", it: "Difficoltà" },

    // Why the launcher or the game did not do it: a sentence for each of their words
    "why.no-game": { en: "The game is not running.", de: "Das Spiel läuft nicht.", es: "El juego no está abierto.", fr: "Le jeu n'est pas lancé.", it: "Il gioco non è avviato." },
    "why.silent": { en: "The game does not answer.", de: "Das Spiel antwortet nicht.", es: "El juego no responde.", fr: "Le jeu ne répond pas.", it: "Il gioco non risponde." },
    "why.no-answer": {
      en: "The game did not answer in time. Look at the screen before trying again.", de: "Das Spiel hat nicht rechtzeitig geantwortet. Sieh auf den Bildschirm, bevor du es noch einmal versuchst.",
      es: "El juego no ha respondido a tiempo. Mira la pantalla antes de volver a intentarlo.", fr: "Le jeu n'a pas répondu à temps. Vérifie à l'écran avant de recommencer.", it: "Il gioco non ha risposto in tempo. Guarda lo schermo prima di riprovare." },
    "why.not-written": {
      en: "The launcher could not pass the command to the game.", de: "Der Launcher konnte den Befehl nicht an das Spiel weitergeben.",
      es: "El launcher no ha podido pasar la orden al juego.", fr: "Le launcher n'a pas pu transmettre la commande au jeu.", it: "Il launcher non è riuscito a passare il comando al gioco." },
    "why.not-in-song": { en: "No song is being played.", de: "Es läuft kein Song.", es: "No hay ninguna canción en curso.", fr: "Aucune chanson en cours.", it: "Nessuna canzone in corso." },
    "why.online": { en: "Not during an online game.", de: "Nicht während eines Online-Spiels.", es: "No durante una partida en línea.", fr: "Pas pendant une partie en ligne.", it: "Non durante una partita online." },
    "why.menu-open": {
      en: "A player has a menu open in the game. Close it and try again.", de: "Ein Spieler hat im Spiel ein Menü offen. Schließe es und versuche es noch einmal.",
      es: "Un jugador tiene un menú abierto en el juego. Ciérralo y vuelve a intentarlo.", fr: "Un joueur a un menu ouvert dans le jeu. Referme-le et recommence.", it: "Un giocatore ha un menu aperto nel gioco. Chiudilo e riprova." },
    "why.not-paused": { en: "The game did not pause the song.", de: "Das Spiel hat den Song nicht angehalten.", es: "El juego no ha puesto la canción en pausa.", fr: "Le jeu n'a pas mis la chanson en pause.", it: "Il gioco non ha messo in pausa la canzone." },
    "why.refused": { en: "The game refused.", de: "Das Spiel hat abgelehnt.", es: "El juego lo ha rechazado.", fr: "Le jeu a refusé.", it: "Il gioco ha rifiutato." },
    "why.no-player": { en: "Nobody plays there any more.", de: "Dort spielt niemand mehr.", es: "Ya no hay ningún jugador en ese puesto.", fr: "Il n'y a plus de joueur à cette place.", it: "Non c'è più nessun giocatore in quel posto." },
    "why.last-player": {
      en: "This is the only player: they cannot be removed from here.", de: "Das ist der einzige Spieler: Von hier aus kann er nicht entfernt werden.",
      es: "Es el único jugador: no se puede quitar desde aquí.", fr: "C'est le seul joueur : il ne peut pas être retiré d'ici.", it: "È l'unico giocatore: non può essere tolto da qui." },
    "why.place-taken": { en: "This spot is already taken.", de: "Dieser Platz ist schon besetzt.", es: "Ese puesto ya está ocupado.", fr: "Cette place est déjà prise.", it: "Questo posto è già occupato." },
    "why.nobody-free": {
      en: "No free player for this spot: it takes a connected controller that is not playing.", de: "Kein freier Spieler für diesen Platz: Es braucht einen verbundenen Controller, der nicht mitspielt.",
      es: "No hay ningún jugador libre para ese puesto: hace falta un mando conectado que no esté jugando.", fr: "Aucun joueur libre pour cette place : il faut une manette connectée qui ne joue pas.", it: "Nessun giocatore libero per questo posto: serve un controller collegato che non stia giocando." },
    "why.wrong-instrument": { en: "This instrument does not fit this spot.", de: "Dieses Instrument passt nicht zu diesem Platz.", es: "Ese instrumento no corresponde a ese puesto.", fr: "Cet instrument ne va pas à cette place.", it: "Questo strumento non va bene per questo posto." },
    "why.not-quickplay": { en: "Only possible in Quickplay.", de: "Nur in Quickplay möglich.", es: "Solo es posible en Quickplay.", fr: "Possible seulement en Quickplay.", it: "Possibile solo in Quickplay." },
    "why.song-over": { en: "The song is already over.", de: "Der Song ist schon zu Ende.", es: "La canción ya ha terminado.", fr: "La chanson est déjà finie.", it: "La canzone è già finita." },
    "why.setlist": {
      en: "The game is changing songs. Try again in a moment.", de: "Das Spiel wechselt gerade den Song. Versuche es gleich noch einmal.",
      es: "El juego está cambiando de canción. Vuelve a intentarlo en un momento.", fr: "Le jeu est en train de changer de chanson. Recommence dans un instant.", it: "Il gioco sta cambiando canzone. Riprova tra un attimo." },
    "why.last-song": {
      en: "This is the last song of the list: add a song to the queue to be able to skip.", de: "Das ist der letzte Song der Liste: Füge der Warteschlange einen Song hinzu, um überspringen zu können.",
      es: "Es la última canción de la lista: añade una canción a la cola para poder saltarla.", fr: "C'est la dernière chanson de la liste : ajoute une chanson à la file pour pouvoir passer.", it: "È l'ultima canzone della lista: aggiungi una canzone alla coda per poterla saltare." },
    "why.unknown-song": { en: "The game does not know this song.", de: "Das Spiel kennt diesen Song nicht.", es: "El juego no conoce esta canción.", fr: "Le jeu ne connaît pas cette chanson.", it: "Il gioco non conosce questa canzone." },
    "why.too-many": { en: "The queue is full.", de: "Die Warteschlange ist voll.", es: "La cola está llena.", fr: "La file est pleine.", it: "La coda è piena." },
    "why.changed": { en: "The queue changed meanwhile. Here it is, up to date.", de: "Die Warteschlange hat sich inzwischen geändert. Hier ist sie, auf dem neuesten Stand.", es: "La cola ha cambiado mientras tanto. Aquí está, al día.", fr: "La file a changé entre-temps. La voici à jour.", it: "Nel frattempo la coda è cambiata. Eccola aggiornata." },
    "why.vote-open": { en: "A vote is already open.", de: "Es läuft schon eine Abstimmung.", es: "Ya hay una votación abierta.", fr: "Un vote est déjà ouvert.", it: "C'è già una votazione aperta." },
    "why.vote-over": { en: "This vote is over.", de: "Diese Abstimmung ist beendet.", es: "Esta votación ha terminado.", fr: "Ce vote est terminé.", it: "Questa votazione è finita." },
    "why.vote-full": { en: "This vote already has all its songs.", de: "Diese Abstimmung hat schon alle ihre Songs.", es: "Esta votación ya tiene todas sus canciones.", fr: "Ce vote a déjà toutes ses chansons.", it: "Questa votazione ha già tutte le sue canzoni." },
    "why.too-few": { en: "It takes at least two different songs.", de: "Es braucht mindestens zwei verschiedene Songs.", es: "Hacen falta al menos dos canciones distintas.", fr: "Il faut au moins deux chansons différentes.", it: "Servono almeno due canzoni diverse." },
    "why.alone": { en: "It takes at least two devices on this page.", de: "Es braucht mindestens zwei Geräte auf dieser Seite.", es: "Hacen falta al menos dos dispositivos en esta página.", fr: "Il faut au moins deux appareils sur cette page.", it: "Servono almeno due dispositivi su questa pagina." },
    "why.bad-name": { en: "It needs a name.", de: "Es braucht einen Namen.", es: "Hace falta un nombre.", fr: "Il faut un nom.", it: "Serve un nome." },
    "why.no-first-profile": { en: "First create the first profile in the launcher.", de: "Erstelle zuerst das erste Profil im Launcher.", es: "Crea antes el primer perfil en el launcher.", fr: "Crée d'abord le premier profil dans le launcher.", it: "Crea prima il primo profilo nel launcher." },
    "why.bad-choice": { en: "This choice is no longer possible.", de: "Diese Auswahl ist nicht mehr möglich.", es: "Esa opción ya no es posible.", fr: "Ce choix n'est plus possible.", it: "Questa scelta non è più possibile." },
    "why.not-saved": { en: "The launcher could not save the change.", de: "Der Launcher konnte die Änderung nicht speichern.", es: "El launcher no ha podido guardar el cambio.", fr: "Le launcher n'a pas pu enregistrer le changement.", it: "Il launcher non è riuscito a salvare la modifica." },
    "why.busy": { en: "The launcher is busy. Try again in a moment.", de: "Der Launcher ist beschäftigt. Versuche es gleich noch einmal.", es: "El launcher está ocupado. Vuelve a intentarlo en un momento.", fr: "Le launcher est occupé. Recommence dans un instant.", it: "Il launcher è occupato. Riprova tra un attimo." },
    "why.far": { en: "Only devices of the local network are accepted.", de: "Nur Geräte im lokalen Netzwerk werden akzeptiert.", es: "Solo se aceptan dispositivos de la red local.", fr: "Seuls les appareils du réseau local sont acceptés.", it: "Sono accettati solo i dispositivi della rete locale." },
    "why.offline": { en: "The launcher does not answer. It has to stay open on the PC.", de: "Der Launcher antwortet nicht. Er muss auf dem PC geöffnet bleiben.", es: "El launcher no responde. Tiene que seguir abierto en el PC.", fr: "Le launcher ne répond pas. Il doit rester ouvert sur le PC.", it: "Il launcher non risponde. Deve restare aperto sul PC." },
    "failed.command": { en: "The command was not carried out.", de: "Der Befehl wurde nicht ausgeführt.", es: "La orden no se ha ejecutado.", fr: "La commande n'a pas été faite.", it: "Il comando non è stato eseguito." },
    "failed.players": { en: "The profiles could not be read.", de: "Die Profile konnten nicht gelesen werden.", es: "No se han podido leer los perfiles.", fr: "Les profils n'ont pas pu être lus.", it: "Non è stato possibile leggere i profili." },
    "failed.who": { en: "The choice was not saved.", de: "Die Auswahl wurde nicht gespeichert.", es: "La elección no se ha guardado.", fr: "Le choix n'a pas été enregistré.", it: "La scelta non è stata salvata." },
    "failed.queue": { en: "The queue did not change.", de: "Die Warteschlange hat sich nicht geändert.", es: "La cola no ha cambiado.", fr: "La file n'a pas changé.", it: "La coda non è cambiata." },
    "failed.add": { en: "The song was not added.", de: "Der Song wurde nicht hinzugefügt.", es: "La canción no se ha añadido.", fr: "La chanson n'a pas été ajoutée.", it: "La canzone non è stata aggiunta." },
    "failed.vote": { en: "The vote was not counted.", de: "Die Stimme wurde nicht gezählt.", es: "El voto no se ha tenido en cuenta.", fr: "Le vote n'a pas été pris en compte.", it: "Il voto non è stato conteggiato." },
    "failed.read": { en: "The reading did not start.", de: "Das Einlesen wurde nicht gestartet.", es: "La lectura no ha empezado.", fr: "La lecture n'a pas démarré.", it: "La lettura non è iniziata." },
    "failed.profile": { en: "The profile was not created.", de: "Das Profil wurde nicht erstellt.", es: "El perfil no se ha creado.", fr: "Le profil n'a pas été créé.", it: "Il profilo non è stato creato." },

    // The song being played
    "status.unreachable": { en: "Launcher unreachable", de: "Launcher nicht erreichbar", es: "Launcher inaccesible", fr: "Launcher injoignable", it: "Launcher irraggiungibile" },
    "status.off": { en: "Game closed", de: "Spiel geschlossen", es: "Juego cerrado", fr: "Jeu fermé", it: "Gioco chiuso" },
    "status.silent": { en: "Game not answering", de: "Spiel antwortet nicht", es: "El juego no responde", fr: "Jeu sans réponse", it: "Il gioco non risponde" },
    "status.menus": { en: "Game connected · In the menus", de: "Spiel verbunden · In den Menüs", es: "Juego conectado · En los menús", fr: "Jeu connecté · Dans les menus", it: "Gioco connesso · Nei menu" },
    "status.song": { en: "Game connected · In a song", de: "Spiel verbunden · Im Song", es: "Juego conectado · En una canción", fr: "Jeu connecté · En chanson", it: "Gioco connesso · In una canzone" },
    "status.paused": { en: "Game connected · Paused", de: "Spiel verbunden · Pausiert", es: "Juego conectado · En pausa", fr: "Jeu connecté · En pause", it: "Gioco connesso · In pausa" },
    "now.none": { en: "The game", de: "Das Spiel", es: "El juego", fr: "Le jeu", it: "Il gioco" },
    "now.playing": { en: "Now playing", de: "Läuft gerade", es: "En curso", fr: "En cours", it: "In corso" },
    "now.paused": { en: "Paused", de: "Pausiert", es: "En pausa", fr: "En pause", it: "In pausa" },
    "now.over": { en: "Finished", de: "Beendet", es: "Terminada", fr: "Terminée", it: "Finita" },
    "now.over.line": { en: "finished", de: "beendet", es: "terminada", fr: "terminée", it: "finita" },
    "now.left": { en: "{time} left", de: "noch {time}", es: "quedan {time}", fr: "{time} restantes", it: "{time} rimanenti" },
    "now.off": { en: "The game is not running", de: "Das Spiel läuft nicht", es: "El juego no está abierto", fr: "Le jeu n'est pas lancé", it: "Il gioco non è avviato" },
    "now.silent": { en: "The game does not answer", de: "Das Spiel antwortet nicht", es: "El juego no responde", fr: "Le jeu ne répond pas", it: "Il gioco non risponde" },
    "now.menus": { en: "No song is being played", de: "Es läuft kein Song", es: "Ninguna canción en curso", fr: "Aucune chanson en cours", it: "Nessuna canzone in corso" },
    "now.unreachable.line": {
      en: "The launcher has to stay open on the PC, and the device on the same network.", de: "Der Launcher muss auf dem PC geöffnet bleiben und das Gerät im selben Netzwerk sein.",
      es: "El launcher tiene que seguir abierto en el PC, y el dispositivo en la misma red.", fr: "Le launcher doit rester ouvert sur le PC, et l'appareil sur le même réseau.", it: "Il launcher deve restare aperto sul PC, e il dispositivo sulla stessa rete." },
    "now.off.line": {
      en: "Start it from the launcher. You can already prepare the queue.", de: "Starte es über den Launcher. Die Warteschlange kannst du schon vorbereiten.",
      es: "Ábrelo desde el launcher. Ya puedes preparar la cola.", fr: "Lance-le depuis le launcher. Tu peux déjà préparer la file d'attente.", it: "Avvialo dal launcher. Puoi già preparare la coda." },
    "now.silent.line": {
      en: "It is starting, or it was started before this page was turned on: in that case, start it again.", de: "Es startet gerade, oder es wurde gestartet, bevor diese Seite eingeschaltet war: Starte es dann neu.",
      es: "Está arrancando, o se abrió antes de activar esta página: en ese caso, vuelve a abrirlo.", fr: "Il démarre, ou il a été lancé avant d'activer cette page : dans ce cas, relance-le.", it: "Si sta avviando, oppure è stato avviato prima di attivare questa pagina: in quel caso, riavvialo." },
    "now.menus.line": {
      en: "Choose a song in the game. You can prepare the next ones here.", de: "Wähle im Spiel einen Song. Die nächsten kannst du hier vorbereiten.",
      es: "Elige una canción en el juego. Aquí puedes preparar las siguientes.", fr: "Choisis une chanson dans le jeu. Tu peux préparer la suite ici.", it: "Scegli una canzone nel gioco. Qui puoi preparare le prossime." },
    "now.online": { en: "Online game: the commands are turned off.", de: "Online-Spiel: Die Befehle sind ausgeschaltet.", es: "Partida en línea: las órdenes están desactivadas.", fr: "Partie en ligne : les commandes sont désactivées.", it: "Partita online: i comandi sono disattivati." },
    "now.menu": {
      en: "A player has a menu open in the game: most commands wait until it is closed.", de: "Ein Spieler hat im Spiel ein Menü offen: Die meisten Befehle warten, bis es geschlossen wird.",
      es: "Un jugador tiene un menú abierto en el juego: la mayoría de las órdenes esperan a que lo cierre.", fr: "Un joueur a un menu ouvert dans le jeu : la plupart des commandes attendent qu'il le ferme.", it: "Un giocatore ha un menu aperto nel gioco: quasi tutti i comandi aspettano che lo chiuda." },
    "pause": { en: "Pause", de: "Pause", es: "Pausa", fr: "Pause", it: "Pausa" },
    "resume": { en: "Resume", de: "Fortsetzen", es: "Reanudar", fr: "Reprendre", it: "Riprendi" },
    "skip": { en: "Skip", de: "Überspringen", es: "Saltar", fr: "Passer", it: "Salta" },
    "skip.title": { en: "Skip this song?", de: "Diesen Song überspringen?", es: "¿Saltar esta canción?", fr: "Passer cette chanson ?", it: "Saltare questa canzone?" },
    "skip.next": { en: "The next one is “{title}”.", de: "Der nächste ist „{title}“.", es: "La siguiente es «{title}».", fr: "La suivante est « {title} ».", it: "La prossima è «{title}»." },
    "skip.none": { en: "The queue has no song.", de: "In der Warteschlange ist kein Song.", es: "No hay ninguna canción en la cola.", fr: "Aucune chanson n'est dans la file.", it: "Nella coda non c'è nessuna canzone." },
    "skip.done": { en: "Song skipped", de: "Song übersprungen", es: "Canción saltada", fr: "Chanson passée", it: "Canzone saltata" },

    // Who plays
    "players": { en: ["{n} player", "{n} players"], de: ["{n} Spieler", "{n} Spieler"], es: ["{n} jugador", "{n} jugadores"], fr: ["{n} joueur", "{n} joueurs"], it: ["{n} giocatore", "{n} giocatori"] },
    "player": { en: "Player", de: "Spieler", es: "Jugador", fr: "Joueur", it: "Giocatore" },
    "player.n": { en: "Player {n}", de: "Spieler {n}", es: "Jugador {n}", fr: "Joueur {n}", it: "Giocatore {n}" },
    "slot.free": { en: "Free spot · {parts}", de: "Freier Platz · {parts}", es: "Puesto libre · {parts}", fr: "Emplacement libre · {parts}", it: "Posto libero · {parts}" },
    "or": { en: " or ", de: " oder ", es: " o ", fr: " ou ", it: " o " },
    "slot.nobody": { en: "No free controller for this spot", de: "Kein freier Controller für diesen Platz", es: "Ningún mando libre para este puesto", fr: "Aucune manette libre pour cette place", it: "Nessun controller libero per questo posto" },
    "slot.unknown": { en: "unknown instrument", de: "unbekanntes Instrument", es: "instrumento desconocido", fr: "instrument inconnu", it: "strumento sconosciuto" },
    "slot.level": { en: "Difficulty: {level}", de: "Schwierigkeit: {level}", es: "Dificultad: {level}", fr: "Difficulté : {level}", it: "Difficoltà: {level}" },
    "slot.level.unknown": { en: "unknown", de: "unbekannt", es: "desconocida", fr: "inconnue", it: "sconosciuta" },
    "slot.choosing": { en: "Choosing in the game's menu", de: "Wählt im Menü des Spiels", es: "Eligiendo en el menú del juego", fr: "Choisit dans le menu du jeu", it: "Sta scegliendo nel menu del gioco" },
    "remove": { en: "Remove", de: "Entfernen", es: "Quitar", fr: "Retirer", it: "Togli" },
    "remove.title": { en: "Remove {name}?", de: "{name} entfernen?", es: "¿Quitar a {name}?", fr: "Retirer {name} ?", it: "Togliere {name}?" },
    "remove.text": { en: "{part}: stops for this song.", de: "{part}: endet für diesen Song.", es: "{part}: se detiene en esta canción.", fr: "{part} : s'arrête pour cette chanson.", it: "{part}: si ferma per questa canzone." },
    "remove.done": { en: "Removed: {name}", de: "Entfernt: {name}", es: "Quitado: {name}", fr: "Retiré : {name}", it: "Tolto: {name}" },
    "add.player": { en: "Add a player", de: "Spieler hinzufügen", es: "Añadir un jugador", fr: "Ajouter un joueur", it: "Aggiungi un giocatore" },
    "add": { en: "Add", de: "Hinzufügen", es: "Añadir", fr: "Ajouter", it: "Aggiungi" },
    "add.text": { en: "They join the song being played.", de: "Er steigt in den laufenden Song ein.", es: "Entra en la canción en curso.", fr: "Il entre dans la chanson en cours.", it: "Entra nella canzone in corso." },
    "add.done": { en: "Player added", de: "Spieler hinzugefügt", es: "Jugador añadido", fr: "Joueur ajouté", it: "Giocatore aggiunto" },
    "difficulty.title": { en: "Difficulty · {name}", de: "Schwierigkeit · {name}", es: "Dificultad · {name}", fr: "Difficulté · {name}", it: "Difficoltà · {name}" },
    "difficulty.text": { en: "The whole band sees the change.", de: "Die ganze Band sieht die Änderung.", es: "Todo el grupo ve el cambio.", fr: "Tout le groupe voit le changement.", it: "Tutta la band vede il cambiamento." },
    "difficulty.new": { en: "New difficulty", de: "Neue Schwierigkeit", es: "Nueva dificultad", fr: "Nouvelle difficulté", it: "Nuova difficoltà" },
    "difficulty.done": { en: "{name}: {level}", de: "{name}: {level}", es: "{name}: {level}", fr: "{name} : {level}", it: "{name}: {level}" },
    "change": { en: "Change", de: "Ändern", es: "Cambiar", fr: "Changer", it: "Cambia" },
    "pauses": { en: "The song is paused for a short moment.", de: "Der Song wird kurz angehalten.", es: "La canción se pone en pausa un instante.", fr: "La chanson est mise en pause un court instant.", it: "La canzone viene messa in pausa per un attimo." },
    "who.change": { en: "Change profile", de: "Profil wechseln", es: "Cambiar de perfil", fr: "Changer de profil", it: "Cambia profilo" },
    "who.choose": { en: "Choose a profile", de: "Profil wählen", es: "Elegir un perfil", fr: "Choisir un profil", it: "Scegli un profilo" },
    "who.title": { en: "Who is player {n}?", de: "Wer ist Spieler {n}?", es: "¿Quién es el jugador {n}?", fr: "Qui est le joueur {n} ?", it: "Chi è il giocatore {n}?" },
    "who.in-game": {
      en: "The game takes this choice the next time it starts. To change right now, use its Start menu: Change profile.", de: "Das Spiel übernimmt diese Auswahl beim nächsten Start. Um sofort zu wechseln, nutze sein Startmenü: Change profile.",
      es: "El juego tomará esta elección la próxima vez que se abra. Para cambiar ahora mismo, usa su menú Start: Change profile.", fr: "Le jeu prendra ce choix à son prochain lancement. Pour changer tout de suite, passe par son menu Start : Change profile.", it: "Il gioco userà questa scelta al prossimo avvio. Per cambiare subito, usa il suo menu Start: Change profile." },
    "who.not-in-game": {
      en: "The song being played will count for the chosen profile. The game shows the new name the next time it starts.", de: "Der laufende Song zählt für das gewählte Profil. Das Spiel zeigt den neuen Namen beim nächsten Start.",
      es: "La canción en curso contará para el perfil elegido. El juego mostrará el nuevo nombre la próxima vez que se abra.", fr: "La chanson en cours comptera pour le profil choisi. Le jeu montrera le nouveau nom à son prochain lancement.", it: "La canzone in corso conterà per il profilo scelto. Il gioco mostrerà il nuovo nome al prossimo avvio." },
    "who.first": { en: "The launcher changes to this profile too.", de: "Auch der Launcher wechselt zu diesem Profil.", es: "El launcher también pasará a ese perfil.", fr: "Le launcher aussi passera à ce profil.", it: "Anche il launcher passerà a questo profilo." },
    "who.name-only": { en: "A name, without a profile", de: "Ein Name, ohne Profil", es: "Un nombre, sin perfil", fr: "Un nom, sans profil", it: "Un nome, senza profilo" },
    "who.nobody": { en: "Nobody", de: "Niemand", es: "Nadie", fr: "Personne", it: "Nessuno" },
    "who.done": { en: "Player {n} saved", de: "Spieler {n} gespeichert", es: "Jugador {n} guardado", fr: "Joueur {n} enregistré", it: "Giocatore {n} salvato" },
    "choose": { en: "Choose", de: "Wählen", es: "Elegir", fr: "Choisir", it: "Scegli" },
    "profile": { en: "Profile", de: "Profil", es: "Perfil", fr: "Profil", it: "Profilo" },
    "name": { en: "Name", de: "Name", es: "Nombre", fr: "Nom", it: "Nome" },

    // The queue
    "queue.add-song": { en: "Add a song", de: "Song hinzufügen", es: "Añadir una canción", fr: "Ajouter une chanson", it: "Aggiungi una canzone" },
    "queue.note.live": { en: "The changes apply at the end of the song being played.", de: "Die Änderungen gelten ab dem Ende des laufenden Songs.", es: "Los cambios se aplican al terminar la canción en curso.", fr: "Les modifications s'appliquent à la fin de la chanson en cours.", it: "Le modifiche si applicano alla fine della canzone in corso." },
    "queue.note.waiting": {
      en: "These songs will follow the next song started in Quickplay.", de: "Diese Songs folgen auf den nächsten Song, der in Quickplay gestartet wird.",
      es: "Estas canciones irán después de la próxima canción que se inicie en Quickplay.", fr: "Ces chansons s'ajouteront à la suite de la prochaine chanson lancée en Quickplay.", it: "Queste canzoni seguiranno la prossima canzone avviata in Quickplay." },
    "queue.first": { en: "“{title}” is now first in the queue", de: "„{title}“ steht jetzt vorne in der Warteschlange", es: "«{title}» pasa al principio de la cola", fr: "« {title} » passe en tête de la file", it: "«{title}» passa in testa alla coda" },
    "queue.added": { en: "“{title}” added to the queue", de: "„{title}“ zur Warteschlange hinzugefügt", es: "«{title}» añadida a la cola", fr: "« {title} » ajoutée à la file", it: "«{title}» aggiunta alla coda" },
    "queue.up": { en: "Move {title} up", de: "{title} nach oben", es: "Subir {title}", fr: "Monter {title}", it: "Sposta su {title}" },
    "queue.down": { en: "Move {title} down", de: "{title} nach unten", es: "Bajar {title}", fr: "Descendre {title}", it: "Sposta giù {title}" },
    "queue.remove": { en: "Remove {title} from the queue", de: "{title} aus der Warteschlange entfernen", es: "Quitar {title} de la cola", fr: "Retirer {title} de la file", it: "Togli {title} dalla coda" },
    "queue.drag": { en: "Drag to move", de: "Zum Verschieben ziehen", es: "Arrastra para mover", fr: "Glisser pour déplacer", it: "Trascina per spostare" },
    "queue.coming": { en: "{title} · already planned by the game", de: "{title} · vom Spiel schon vorgesehen", es: "{title} · ya prevista por el juego", fr: "{title} · déjà prévue par le jeu", it: "{title} · già prevista dal gioco" },
    "queue.empty": { en: "The queue is empty.", de: "Die Warteschlange ist leer.", es: "La cola está vacía.", fr: "La file est vide.", it: "La coda è vuota." },
    "queue.clear": { en: "Clear the queue", de: "Warteschlange leeren", es: "Vaciar la cola", fr: "Vider la file", it: "Svuota la coda" },
    "queue.clear.title": { en: "Clear the queue?", de: "Warteschlange leeren?", es: "¿Vaciar la cola?", fr: "Vider la file ?", it: "Svuotare la coda?" },
    "queue.clear.yes": { en: "Clear", de: "Leeren", es: "Vaciar", fr: "Vider", it: "Svuota" },
    "queue.clear.text": {
      en: ["{n} song is removed from the queue.", "{n} songs are removed from the queue."], de: ["{n} Song wird aus der Warteschlange entfernt.", "{n} Songs werden aus der Warteschlange entfernt."],
      es: ["Se quita {n} canción de la cola.", "Se quitan {n} canciones de la cola."], fr: ["{n} chanson est retirée de la file d'attente.", "{n} chansons sont retirées de la file d'attente."], it: ["{n} canzone viene tolta dalla coda.", "{n} canzoni vengono tolte dalla coda."] },
    "queue.cleared": { en: "Queue cleared", de: "Warteschlange geleert", es: "Cola vaciada", fr: "File vidée", it: "Coda svuotata" },
    "songs.n": { en: ["{n} song", "{n} songs"], de: ["{n} Song", "{n} Songs"], es: ["{n} canción", "{n} canciones"], fr: ["{n} chanson", "{n} chansons"], it: ["{n} canzone", "{n} canzoni"] },

    // The vote
    "vote": { en: "Vote", de: "Abstimmung", es: "Votación", fr: "Vote", it: "Votazione" },
    "vote.title": { en: "Vote: the next song", de: "Abstimmung: der nächste Song", es: "Votación: la próxima canción", fr: "Vote : la chanson suivante", it: "Votazione: la prossima canzone" },
    "vote.propose": { en: "Suggest a song", de: "Song vorschlagen", es: "Proponer una canción", fr: "Proposer une chanson", it: "Proponi una canzone" },
    "vote.end": { en: "End the vote", de: "Abstimmung beenden", es: "Terminar la votación", fr: "Terminer le vote", it: "Chiudi la votazione" },
    "vote.go": { en: "See the songs and vote", de: "Songs ansehen und abstimmen", es: "Ver las canciones y votar", fr: "Voir les chansons et voter", it: "Guarda le canzoni e vota" },
    "vote.start": { en: "Start a vote", de: "Abstimmung starten", es: "Iniciar una votación", fr: "Lancer un vote", it: "Avvia una votazione" },
    "vote.cancelled": { en: "Vote cancelled", de: "Abstimmung abgebrochen", es: "Votación cancelada", fr: "Vote annulé", it: "Votazione annullata" },
    "vote.nobody": { en: "Vote over: nobody voted", de: "Abstimmung beendet: Niemand hat abgestimmt", es: "Votación terminada: nadie ha votado", fr: "Vote terminé : personne n'a voté", it: "Votazione finita: nessuno ha votato" },
    "vote.won": {
      en: ["“{title}” wins with {n} vote", "“{title}” wins with {n} votes"], de: ["„{title}“ gewinnt mit {n} Stimme", "„{title}“ gewinnt mit {n} Stimmen"],
      es: ["«{title}» gana con {n} voto", "«{title}» gana con {n} votos"], fr: ["« {title} » gagne avec {n} voix", "« {title} » gagne avec {n} voix"], it: ["«{title}» vince con {n} voto", "«{title}» vince con {n} voti"] },
    "vote.drawn": { en: ", drawn by lot", de: ", durch das Los", es: ", por sorteo", fr: ", au tirage au sort", it: ", per sorteggio" },
    "vote.won.not-queued": { en: "{won}, but is not in the queue.", de: "{won}, ist aber nicht in der Warteschlange.", es: "{won}, pero no está en la cola.", fr: "{won}, mais n'est pas dans la file.", it: "{won}, ma non è nella coda." },
    "vote.won.first": { en: "{won}: it is now first in the queue", de: "{won}: jetzt vorne in der Warteschlange", es: "{won}: pasa al principio de la cola", fr: "{won} : elle passe en tête de la file", it: "{won}: passa in testa alla coda" },
    "vote.opened": { en: "A vote is open for the next song", de: "Es wird über den nächsten Song abgestimmt", es: "Hay una votación abierta para la próxima canción", fr: "Un vote est ouvert pour la chanson suivante", it: "È aperta una votazione per la prossima canzone" },
    "vote.alone": { en: "A vote takes at least two devices on this page.", de: "Eine Abstimmung braucht mindestens zwei Geräte auf dieser Seite.", es: "Una votación necesita al menos dos dispositivos en esta página.", fr: "Un vote demande au moins deux appareils sur cette page.", it: "Una votazione richiede almeno due dispositivi su questa pagina." },
    "vote.for-song": { en: ["{n} vote", "{n} votes"], de: ["{n} Stimme", "{n} Stimmen"], es: ["{n} voto", "{n} votos"], fr: ["{n} voix", "{n} voix"], it: ["{n} voto", "{n} voti"] },
    "vote.votes": { en: ["{n} vote", "{n} votes"], de: ["{n} Stimme", "{n} Stimmen"], es: ["{n} voto", "{n} votos"], fr: ["{n} vote", "{n} votes"], it: ["{n} voto", "{n} voti"] },
    "vote.devices": { en: ["{n} device", "{n} devices"], de: ["{n} Gerät", "{n} Geräte"], es: ["{n} dispositivo", "{n} dispositivos"], fr: ["{n} appareil", "{n} appareils"], it: ["{n} dispositivo", "{n} dispositivi"] },
    "vote.over": { en: "Vote over", de: "Abstimmung zu Ende", es: "Fin de la votación", fr: "Fin du vote", it: "Fine della votazione" },
    "vote.from.queue": { en: "The first {n} of the queue", de: "Die ersten {n} der Warteschlange", es: "Las {n} primeras de la cola", fr: "Les {n} premières de la file", it: "Le prime {n} della coda" },
    "vote.from.search": { en: "{n} at random among the {all} of your search", de: "{n} zufällige aus den {all} deiner Suche", es: "{n} al azar entre las {all} de tu búsqueda", fr: "{n} au hasard parmi les {all} de ta recherche", it: "{n} a caso tra le {all} della tua ricerca" },
    "vote.from.random": { en: "{n} at random", de: "{n} zufällige", es: "{n} al azar", fr: "{n} au hasard", it: "{n} a caso" },
    "vote.start.yes": { en: "Start", de: "Starten", es: "Iniciar", fr: "Lancer", it: "Avvia" },
    "vote.start.text": {
      en: "Each device votes once, and can suggest a song. The winner goes first in the queue.", de: "Jedes Gerät stimmt einmal ab und kann einen Song vorschlagen. Der Gewinner kommt vorne in die Warteschlange.",
      es: "Cada dispositivo vota una vez y puede proponer una canción. La ganadora pasa al principio de la cola.", fr: "Chaque appareil vote une fois, et peut proposer une chanson. La gagnante passe en tête de la file.", it: "Ogni dispositivo vota una volta e può proporre una canzone. La vincente passa in testa alla coda." },
    "vote.songs": { en: "Songs to choose from", de: "Songs zur Auswahl", es: "Canciones propuestas", fr: "Chansons proposées", it: "Canzoni proposte" },
    "vote.length": { en: "Length", de: "Dauer", es: "Duración", fr: "Durée", it: "Durata" },
    "vote.end.title": { en: "End the vote?", de: "Abstimmung beenden?", es: "¿Terminar la votación?", fr: "Terminer le vote ?", it: "Chiudere la votazione?" },
    "vote.end.yes": { en: "End", de: "Beenden", es: "Terminar", fr: "Terminer", it: "Chiudi" },
    "vote.end.how": { en: "The votes so far", de: "Die bisherigen Stimmen", es: "Los votos ya emitidos", fr: "Les votes déjà faits", it: "I voti già dati" },
    "vote.end.count": { en: "They count", de: "Sie zählen", es: "Cuentan", fr: "Ils comptent", it: "Contano" },
    "vote.end.cancel": { en: "Cancel the vote", de: "Abstimmung abbrechen", es: "Cancelar la votación", fr: "Annuler le vote", it: "Annulla la votazione" },
    "vote.proposed": { en: "“{title}” suggested, with your vote", de: "„{title}“ vorgeschlagen, mit deiner Stimme", es: "«{title}» propuesta, con tu voto", fr: "« {title} » proposée, avec ton vote", it: "«{title}» proposta, con il tuo voto" },

    // The songs
    "search.placeholder": { en: "Title, artist, album, genre, source…", de: "Titel, Interpret, Album, Genre, Quelle…", es: "Título, artista, álbum, género, origen…", fr: "Titre, artiste, album, genre, source…", it: "Titolo, artista, album, genere, origine…" },
    "search.label": { en: "Search for a song", de: "Song suchen", es: "Buscar una canción", fr: "Rechercher une chanson", it: "Cerca una canzone" },
    "search.escape": { en: "Esc", de: "Esc", es: "Esc", fr: "Échap", it: "Esc" },
    "search.hint": {
      en: "Enter: add to the queue · Shift+Enter: put it first · Arrows: browse", de: "Eingabe: zur Warteschlange · Umschalt+Eingabe: ganz nach vorne · Pfeile: blättern",
      es: "Intro: añadir a la cola · Mayús+Intro: al principio · Flechas: recorrer", fr: "Entrée : ajouter à la file · Maj+Entrée : en tête · Flèches : parcourir", it: "Invio: aggiungi alla coda · Maiusc+Invio: in testa · Frecce: scorri" },
    "parts.all": { en: "All", de: "Alle", es: "Todas", fr: "Toutes", it: "Tutte" },
    "favourites": { en: "Favorites", de: "Favoriten", es: "Favoritas", fr: "Favoris", it: "Preferite" },
    "favourite.one": { en: "Favorite: {title}", de: "Favorit: {title}", es: "Favorita: {title}", fr: "Favori : {title}", it: "Preferita: {title}" },
    "limits.unfold": { en: "Difficulty by instrument", de: "Schwierigkeit pro Instrument", es: "Dificultad por instrumento", fr: "Difficulté par instrument", it: "Difficoltà per strumento" },
    "limits.fold": { en: "Hide the difficulties", de: "Schwierigkeiten einklappen", es: "Ocultar las dificultades", fr: "Réduire les difficultés", it: "Riduci le difficoltà" },
    "limits.note": {
      en: "From 0, the easiest, to 6. A minimum or a maximum only keeps the songs that have the instrument.", de: "Von 0, am leichtesten, bis 6. Ein Minimum oder Maximum behält nur die Songs mit diesem Instrument.",
      es: "De 0, la más fácil, a 6. Un mínimo o un máximo solo deja las canciones que tienen el instrumento.", fr: "De 0, la plus facile, à 6. Un minimum ou un maximum ne garde que les chansons qui ont l'instrument.", it: "Da 0, la più facile, a 6. Un minimo o un massimo tiene solo le canzoni che hanno lo strumento." },
    "limits.clear": { en: "Clear these filters", de: "Diese Filter löschen", es: "Borrar estos filtros", fr: "Effacer ces filtres", it: "Cancella questi filtri" },
    "limits.most": { en: "{most} at most", de: "höchstens {most}", es: "{most} como máximo", fr: "{most} au plus", it: "{most} al massimo" },
    "limits.least": { en: "{least} or more", de: "ab {least}", es: "{least} o más", fr: "{least} et plus", it: "{least} o più" },
    "limits.both": { en: "{least} to {most}", de: "{least} bis {most}", es: "de {least} a {most}", fr: "{least} à {most}", it: "da {least} a {most}" },
    "limits.min": { en: "{name}, lowest difficulty", de: "{name}, niedrigste Schwierigkeit", es: "{name}, dificultad mínima", fr: "{name}, difficulté minimale", it: "{name}, difficoltà minima" },
    "limits.max": { en: "{name}, highest difficulty", de: "{name}, höchste Schwierigkeit", es: "{name}, dificultad máxima", fr: "{name}, difficulté maximale", it: "{name}, difficoltà massima" },
    "column.title": { en: "Title", de: "Titel", es: "Título", fr: "Titre", it: "Titolo" },
    "column.artist": { en: "Artist", de: "Interpret", es: "Artista", fr: "Artiste", it: "Artista" },
    "column.year": { en: "Year", de: "Jahr", es: "Año", fr: "Année", it: "Anno" },
    "column.genre": { en: "Genre", de: "Genre", es: "Género", fr: "Genre", it: "Genere" },
    "column.length": { en: "Length", de: "Dauer", es: "Duración", fr: "Durée", it: "Durata" },
    "column.source": { en: "Source", de: "Quelle", es: "Origen", fr: "Source", it: "Origine" },
    "column.actions": { en: "Actions", de: "Aktionen", es: "Acciones", fr: "Actions", it: "Azioni" },
    "songs.count": { en: "{shown} of {all}", de: "{shown} von {all}", es: "{shown} de {all}", fr: "{shown} sur {all}", it: "{shown} di {all}" },
    "songs.more": { en: "Show more ({n} left)", de: "Mehr anzeigen (noch {n})", es: "Ver más (quedan {n})", fr: "Afficher la suite ({n} de plus)", it: "Mostra altre (ancora {n})" },
    "songs.read-again": { en: "Read the game's songs again", de: "Songs des Spiels neu einlesen", es: "Volver a leer las canciones del juego", fr: "Relire les chansons du jeu", it: "Rileggi le canzoni del gioco" },
    "songs.reading": { en: "Reading the game's songs…", de: "Songs des Spiels werden eingelesen…", es: "Leyendo las canciones del juego…", fr: "Lecture des chansons du jeu…", it: "Lettura delle canzoni del gioco…" },
    "songs.none": { en: "No song found in the game's folder.", de: "Kein Song im Ordner des Spiels gefunden.", es: "No se ha encontrado ninguna canción en la carpeta del juego.", fr: "Aucune chanson trouvée dans le dossier du jeu.", it: "Nessuna canzone trovata nella cartella del gioco." },
    "songs.none.filters": { en: "No song with these filters.", de: "Kein Song mit diesen Filtern.", es: "Ninguna canción con estos filtros.", fr: "Aucune chanson avec ces filtres.", it: "Nessuna canzone con questi filtri." },
    "songs.none.favourites": { en: "No favorite here: touch ☆ on a song to add it.", de: "Hier ist kein Favorit: Tippe bei einem Song auf ☆, um ihn hinzuzufügen.", es: "No hay ninguna favorita aquí: toca ☆ en una canción para añadirla.", fr: "Aucun favori ici : touche ☆ sur une chanson pour l'ajouter.", it: "Nessuna preferita qui: tocca ☆ su una canzone per aggiungerla." },
    "songs.none.part": { en: "No song with this instrument.", de: "Kein Song mit diesem Instrument.", es: "Ninguna canción con este instrumento.", fr: "Aucune chanson avec cet instrument.", it: "Nessuna canzone con questo strumento." },
    "songs.none.words": { en: "No result. Try with fewer words.", de: "Kein Ergebnis. Versuche es mit weniger Wörtern.", es: "Ningún resultado. Prueba con menos palabras.", fr: "Aucun résultat. Essaie avec moins de mots.", it: "Nessun risultato. Prova con meno parole." },
    "songs.closest": { en: "No result. The closest ones:", de: "Kein Ergebnis. Am ähnlichsten sind:", es: "Ningún resultado. Las más parecidas:", fr: "Aucun résultat. Les plus proches :", it: "Nessun risultato. Le più simili:" },
    "songs.near": { en: "Nothing exactly the same. Close results:", de: "Nichts genau Gleiches. Ähnliche Ergebnisse:", es: "Nada exactamente igual. Resultados parecidos:", fr: "Rien d'exactement pareil. Résultats proches :", it: "Niente di esattamente uguale. Risultati simili:" },
    "song.level": { en: "{part}: {level} of 6", de: "{part}: {level} von 6", es: "{part}: {level} de 6", fr: "{part} : {level} sur 6", it: "{part}: {level} su 6" },
    "song.level.none": { en: "{part}: none", de: "{part}: nicht vorhanden", es: "{part}: no hay", fr: "{part} : absente", it: "{part}: assente" },
    "song.add": { en: "+ Queue", de: "+ Liste", es: "+ Cola", fr: "+ File", it: "+ Coda" },
    "song.add.title": { en: "Add to the queue (Shift: put it first)", de: "Zur Warteschlange hinzufügen (Umschalt: ganz nach vorne)", es: "Añadir a la cola (Mayús: al principio)", fr: "Ajouter à la file (Maj : en tête)", it: "Aggiungi alla coda (Maiusc: in testa)" },
    "song.vote": { en: "+ Vote", de: "+ Wahl", es: "+ Voto", fr: "+ Vote", it: "+ Voto" },
    "song.vote.title": { en: "Suggest for the vote", de: "Zur Abstimmung vorschlagen", es: "Proponer para la votación", fr: "Proposer au vote", it: "Proponi per la votazione" },
    "recent": { en: "Recent searches", de: "Letzte Suchen", es: "Búsquedas recientes", fr: "Recherches récentes", it: "Ricerche recenti" },
    "recent.clear": { en: "Clear", de: "Löschen", es: "Borrar", fr: "Effacer", it: "Cancella" },

    // The profiles
    "profiles.new": { en: "New profile", de: "Neues Profil", es: "Nuevo perfil", fr: "Nouveau profil", it: "Nuovo profilo" },
    "profiles.note": {
      en: "The time spent in songs and the songs played, offline, while this page is turned on. A song counts from its half on.", de: "Die Zeit in Songs und die gespielten Songs, offline, solange diese Seite eingeschaltet ist. Ein Song zählt ab der Hälfte.",
      es: "El tiempo pasado en las canciones y las canciones tocadas, sin conexión, mientras esta página está activada. Una canción cuenta a partir de la mitad.", fr: "Le temps passé dans les chansons et les chansons jouées, hors ligne, quand cette page est activée. Une chanson compte à partir de la moitié.",
      it: "Il tempo passato nelle canzoni e le canzoni suonate, offline, mentre questa pagina è attiva. Una canzone conta da metà in poi." },
    "profile.launcher": { en: "The launcher's profile", de: "Profil des Launchers", es: "Perfil del launcher", fr: "Profil du launcher", it: "Profilo del launcher" },
    "profile.songs": { en: "Songs played", de: "Gespielte Songs", es: "Canciones tocadas", fr: "Chansons jouées", it: "Canzoni suonate" },
    "profile.time": { en: "Time played", de: "Spielzeit", es: "Tiempo de juego", fr: "Temps de jeu", it: "Tempo di gioco" },
    "profile.all": { en: "Show all {n} songs", de: "Alle {n} Songs anzeigen", es: "Ver las {n} canciones", fr: "Afficher les {n} chansons", it: "Mostra tutte le {n} canzoni" },
    "profile.nothing": { en: "Nothing played yet.", de: "Noch nichts gespielt.", es: "Todavía no se ha tocado nada.", fr: "Rien de joué pour l'instant.", it: "Ancora niente di suonato." },
    "profile.create": { en: "Create", de: "Erstellen", es: "Crear", fr: "Créer", it: "Crea" },
    "profile.create.text": { en: "It is made in the launcher, which keeps its current profile.", de: "Es wird im Launcher erstellt, der sein aktuelles Profil behält.", es: "Se crea en el launcher, que conserva su perfil actual.", fr: "Il est créé dans le launcher, qui garde son profil actuel.", it: "Viene creato nel launcher, che mantiene il suo profilo attuale." },
    "profile.created": { en: "Profile “{name}” created", de: "Profil „{name}“ erstellt", es: "Perfil «{name}» creado", fr: "Profil « {name} » créé", it: "Profilo «{name}» creato" },
    "avatar": { en: "Avatar", de: "Avatar", es: "Avatar", fr: "Avatar", it: "Avatar" },
    "avatar.fox": { en: "Fox", de: "Fuchs", es: "Zorro", fr: "Renard", it: "Volpe" },
    "avatar.owl": { en: "Owl", de: "Eule", es: "Búho", fr: "Hibou", it: "Gufo" },
    "avatar.robot": { en: "Robot", de: "Roboter", es: "Robot", fr: "Robot", it: "Robot" },
    "avatar.cat": { en: "Cat", de: "Katze", es: "Gato", fr: "Chat", it: "Gatto" },
    "avatar.skull": { en: "Skull", de: "Totenkopf", es: "Calavera", fr: "Crâne", it: "Teschio" },
    "color": { en: "Color", de: "Farbe", es: "Color", fr: "Couleur", it: "Colore" },
    "color.n": { en: "Color {n}", de: "Farbe {n}", es: "Color {n}", fr: "Couleur {n}", it: "Colore {n}" },
    "color.0": { en: "Orange", de: "Orange", es: "Naranja", fr: "Orange", it: "Arancione" },
    "color.1": { en: "Gold", de: "Gold", es: "Dorado", fr: "Or", it: "Oro" },
    "color.2": { en: "Green", de: "Grün", es: "Verde", fr: "Vert", it: "Verde" },
    "color.3": { en: "Blue", de: "Blau", es: "Azul", fr: "Bleu", it: "Blu" },
    "color.4": { en: "Purple", de: "Violett", es: "Violeta", fr: "Violet", it: "Viola" },
    "color.5": { en: "Pink", de: "Rosa", es: "Rosa", fr: "Rose", it: "Rosa" },

    // The page of a device that is not let in (locked.html). The launcher's own rows are in English in every language.
    "locked.title": { en: "This device is not allowed yet.", de: "Dieses Gerät ist noch nicht zugelassen.", es: "Este dispositivo todavía no está autorizado.", fr: "Cet appareil n'est pas encore autorisé.", it: "Questo dispositivo non è ancora autorizzato." },
    "locked.scan": { en: "Scan the QR code shown in the game while a song is paused.", de: "Scanne den QR-Code, den das Spiel bei einem pausierten Song zeigt.", es: "Escanea el código QR que muestra el juego con una canción en pausa.", fr: "Scanne le QR code affiché dans le jeu quand une chanson est en pause.", it: "Scansiona il codice QR mostrato nel gioco quando una canzone è in pausa." },
    "locked.open": {
      en: "To do without the code, turn on “Connect without the QR code” in the launcher on the PC: Settings, General, Remote control. Then open this page again.",
      de: "Ohne Code geht es, wenn du im Launcher auf dem PC „Connect without the QR code“ einschaltest: Einstellungen, Allgemein, Remote control. Öffne diese Seite dann noch einmal.",
      es: "Para no usar el código, activa «Connect without the QR code» en el launcher del PC: Ajustes, General, Remote control. Después vuelve a abrir esta página.",
      fr: "Pour te passer du code, active « Connect without the QR code » dans le launcher, sur le PC : Paramètres, Général, Remote control. Rouvre ensuite cette page.",
      it: "Per fare a meno del codice, attiva «Connect without the QR code» nel launcher sul PC: Impostazioni, Generale, Remote control. Poi riapri questa pagina." },
  };

  const page = typeof document === "undefined" ? null : document;
  let language = "en", plural = null;
  function speak(wanted) {
    language = LANGUAGES.includes(wanted) ? wanted : "en";
    plural = new Intl.PluralRules(language);
  }

  const put = (text, values) => text.replace(/\{(\w+)\}/g, (_, name) => String(values[name] ?? ""));
  const has = key => key in ALL;
  const t = (key, values = {}) => put(ALL[key][language], values);
  const counted = (key, n, values = {}) => put(ALL[key][language][plural.select(n) === "one" ? 0 : 1], { n, ...values });

  // The page's fixed texts: data-t="key", or data-t-<attribute>="key" for an attribute.
  function fill(root) {
    for (const element of root.querySelectorAll("[data-t]")) element.textContent = t(element.dataset.t);
    for (const name of ["aria-label", "placeholder"]) {
      for (const element of root.querySelectorAll(`[data-t-${name}]`)) element.setAttribute(name, t(element.getAttribute("data-t-" + name)));
    }
  }

  speak(page?.documentElement.lang);
  if (page) fill(page);
  return { LANGUAGES, ALL, t, counted, has, speak, get language() { return language; } };
})();

if (typeof module !== "undefined") module.exports = Texts;
