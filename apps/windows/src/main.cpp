#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>
#include <mmsystem.h>
#include <dwmapi.h>
#include <gdiplus.h>
#include <algorithm>
#include <atomic>
#include <thread>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <ctime>
#include <sstream>
#include <string>
#include <vector>

using namespace Gdiplus;
using Clock = std::chrono::steady_clock;

static HWND g_hwnd = nullptr;
static bool g_dark = true;

enum UiLang { UI_EN = 0, UI_PT, UI_ES, UI_FR, UI_DE, UI_IT,
              UI_LANG_COUNT };
static int g_lang = UI_EN;
static bool g_langOpen = false;
static int g_langHover = -1;
static int LangIdx() {
    return std::max(0, std::min(g_lang, (int)UI_LANG_COUNT - 1));
}
static const wchar_t* const kLangCodes[UI_LANG_COUNT] = {
    L"EN", L"PT", L"ES", L"FR", L"DE", L"IT"};
static const wchar_t* const kLangNames[UI_LANG_COUNT] = {
    L"English", L"Portugu\u00eas", L"Espa\u00f1ol",
    L"Fran\u00e7ais", L"Deutsch", L"Italiano"};
static const wchar_t* const kLangStateValues[UI_LANG_COUNT] = {
    L"en", L"pt", L"es", L"fr", L"de", L"it"};
struct TransEntry {
    const wchar_t* en;
    const wchar_t* tr[4];
};
static const TransEntry kTrans[] = {
    {L"%1 starts", {L"%1 inicios", L"%1 démarrages", L"%1 Starts", L"%1 avvii"}},
    {L"1 start", {L"1 inicio", L"1 démarrage", L"1 Start", L"1 avvio"}},
    {L"A session with this name already exists.", {L"Ya existe una sesión con este nombre.", L"Une session avec ce nom existe déjà.", L"Eine Sitzung mit diesem Namen gibt es schon.", L"Esiste già una sessione con questo nome."}},
    {L"Adjust the selected field", {L"Ajustar el campo seleccionado", L"Ajuster le champ sélectionné", L"Ausgewähltes Feld anpassen", L"Regola il campo selezionato"}},
    {L"Adjust the times to your rhythm: 25/5 is a starting point, not a rule.", {L"Ajusta los tiempos a tu ritmo: 25/5 es un punto de partida, no una regla.", L"Adaptez les durées à votre rythme : 25/5 est un point de départ, pas une règle.", L"Passe die Zeiten an deinen Rhythmus an: 25/5 ist ein Startpunkt, keine Regel.", L"Adatta i tempi al tuo ritmo: 25/5 è un punto di partenza, non una regola."}},
    {L"After 4 blocks, take a longer break (15 minutes).", {L"Después de 4 bloques, toma un descanso más largo (15 minutos).", L"Après 4 blocs, prenez une pause plus longue (15 minutes).", L"Nach 4 Blöcken eine längere Pause machen (15 Minuten).", L"Dopo 4 blocchi, fai una pausa più lunga (15 minuti)."}},
    {L"Again", {L"Otra vez", L"Encore", L"Nochmal", L"Di nuovo"}},
    {L"Alarm", {L"Alarma", L"Alarme", L"Alarm", L"Allarme"}},
    {L"Alarm / Sound", {L"Alarma / Sonido", L"Alarme / Son", L"Alarm / Ton", L"Allarme / Suono"}},
    {L"Alarm sound", {L"Sonido de alarma", L"Son de l'alarme", L"Alarmton", L"Suono allarme"}},
    {L"Audio files (*.wav *.mp3 *.ogg *.m4a *.flac);;All files (*)", {L"Archivos de audio (*.wav *.mp3 *.ogg *.m4a *.flac);;Todos los archivos (*)", L"Fichiers audio (*.wav *.mp3 *.ogg *.m4a *.flac);;Tous les fichiers (*)", L"Audiodateien (*.wav *.mp3 *.ogg *.m4a *.flac);;Alle Dateien (*)", L"File audio (*.wav *.mp3 *.ogg *.m4a *.flac);;Tutti i file (*)"}},
    {L"BREAK", {L"DESCANSO", L"PAUSE", L"PAUSE", L"PAUSA"}},
    {L"COUNTING", {L"CONTANDO", L"EN COURS", L"LÄUFT", L"IN CORSO"}},
    {L"Calm", {L"Calma", L"Calme", L"Ruhig", L"Calma"}},
    {L"Cancel", {L"Cancelar", L"Annuler", L"Abbrechen", L"Annulla"}},
    {L"Choose", {L"Elegir", L"Choisir", L"Auswählen", L"Scegli"}},
    {L"Choose alarm sound", {L"Elegir sonido de alarma", L"Choisir le son de l'alarme", L"Alarmton auswählen", L"Scegli suono allarme"}},
    {L"Choose file…", {L"Elegir archivo…", L"Choisir un fichier…", L"Datei auswählen…", L"Scegli file…"}},
    {L"Classic", {L"Clásico", L"Classique", L"Klassisch", L"Classico"}},
    {L"Copy the time", {L"Copiar el tiempo", L"Copier le temps", L"Zeit kopieren", L"Copia il tempo"}},
    {L"Couldn't play that file — Classic will play.", {L"No se pudo reproducir ese archivo: sonará Clásico.", L"Impossible de lire ce fichier — Classique sera joué.", L"Diese Datei konnte nicht abgespielt werden — Klassisch wird gespielt.", L"Impossibile riprodurre quel file: suonerà Classico."}},
    {L"Counts nothing at all", {L"No cuenta nada", L"Ne compte rien du tout", L"Zählt gar nichts", L"Non conta nulla"}},
    {L"Create", {L"Crear", L"Créer", L"Erstellen", L"Crea"}},
    {L"Current marker  ", {L"Marcador actual  ", L"Marqueur actuel  ", L"Aktueller Marker  ", L"Marcatore attuale  "}},
    {L"Custom file not found — Classic will play.", {L"Archivo personalizado no encontrado: sonará Clásico.", L"Fichier personnalisé introuvable — Classique sera joué.", L"Eigene Datei nicht gefunden — Klassisch wird gespielt.", L"File personalizzato non trovato: suonerà Classico."}},
    {L"Custom file not found — using Classic.", {L"Archivo personalizado no encontrado: se usa Clásico.", L"Fichier personnalisé introuvable — Classique utilisé.", L"Eigene Datei nicht gefunden — Klassisch wird verwendet.", L"File personalizzato non trovato: uso Classico."}},
    {L"Custom sound", {L"Sonido personalizado", L"Son personnalisé", L"Eigener Ton", L"Suono personalizzato"}},
    {L"Dawn", {L"Amanecer", L"Aube", L"Morgenrot", L"Alba"}},
    {L"Delete", {L"Supr", L"Suppr", L"Entf", L"Canc"}},
    {L"Delete session", {L"Eliminar", L"Supprimer", L"Löschen", L"Elimina"}},
    {L"Delete session?", {L"¿Eliminar sesión?", L"Supprimer la session ?", L"Sitzung löschen?", L"Eliminare la sessione?"}},
    {L"Double click", {L"Doble clic", L"Double-clic", L"Doppelklick", L"Doppio clic"}},
    {L"During focus, no phone, no tabs, no quick checks. Note distractions on paper and return.", {L"Durante el enfoque, sin teléfono, sin pestañas, sin vistazos rápidos. Anota las distracciones en papel y vuelve.", L"Pendant la concentration, pas de téléphone, pas d'onglets, pas de vérifications rapides. Notez les distractions sur papier et revenez.", L"Während der Fokuszeit kein Handy, keine Tabs, kein kurzes Nachsehen. Ablenkungen auf Papier notieren und zurück.", L"Durante la concentrazione, niente telefono, niente schede, niente controlli rapidi. Annota le distrazioni su carta e torna."}},
    {L"Each Start counts; time is kept", {L"Cada inicio cuenta", L"Chaque démarrage compte", L"Jeder Start zählt", L"Ogni avvio conta"}},
    {L"Ends at ", {L"Termina a las ", L"Se termine à ", L"Endet um ", L"Termina alle "}},
    {L"Ends at %02d:%02d", {L"Termina a las %02d:%02d", L"Se termine à %02d:%02d", L"Endet um %02d:%02d", L"Termina alle %02d:%02d"}},
    {L"Exit fullscreen / close help", {L"Salir / cerrar ayuda", L"Quitter / fermer l'aide", L"Verlassen / Hilfe schließen", L"Esci / chiudi aiuto"}},
    {L"Export", {L"Exportar", L"Exporter", L"Exportieren", L"Esporta"}},
    {L"FOCUS", {L"ENFOQUE", L"CONCENTRATION", L"FOKUS", L"CONCENTRAZIONE"}},
    {L"Free", {L"Libre", L"Libre", L"Frei", L"Libero"}},
    {L"Fullscreen", {L"Pantalla completa", L"Plein écran", L"Vollbild", L"Schermo intero"}},
    {L"Fullscreen (clock or bar)", {L"Pantalla completa (reloj o barra)", L"Plein écran (horloge ou barre)", L"Vollbild (Uhr oder Leiste)", L"Schermo intero (orologio o barra)"}},
    {L"GENERAL", {L"GENERAL", L"GÉNÉRAL", L"ALLGEMEIN", L"GENERALE"}},
    {L"Give the session a name.", {L"Ponle un nombre a la sesión.", L"Donnez un nom à la session.", L"Gib der Sitzung einen Namen.", L"Dai un nome alla sessione."}},
    {L"HOW TO MAKE IT WORK", {L"CÓMO HACERLO FUNCIONAR", L"COMMENT ÇA MARCHE", L"SO FUNKTIONIERT ES", L"COME FARLO FUNZIONARE"}},
    {L"Help", {L"Ayuda", L"Aide", L"Hilfe", L"Aiuto"}},
    {L"If you finish early, review or plan the next block instead of stopping.", {L"Si terminas antes, repasa o planifica el siguiente bloque en vez de parar.", L"Si vous finissez tôt, révisez ou planifiez le bloc suivant au lieu de vous arrêter.", L"Wenn du früher fertig bist, wiederhole oder plane den nächsten Block, statt aufzuhören.", L"Se finisci prima, ripassa o pianifica il prossimo blocco invece di fermarti."}},
    {L"In Free mode nothing is counted.", {L"En modo Libre no se cuenta nada.", L"En mode Libre, rien n'est compté.", L"Im Frei-Modus wird nichts gezählt.", L"In modalità Libero non viene contato nulla."}},
    {L"Keyboard shortcuts and where things live", {L"Atajos de teclado y dónde está cada cosa", L"Raccourcis clavier et où se trouve chaque chose", L"Tastenkürzel und wo alles ist", L"Scorciatoie da tastiera e dove si trova tutto"}},
    {L"LONG BREAK", {L"DESCANSO LARGO", L"PAUSE LONGUE", L"LANGE PAUSE", L"PAUSA LUNGA"}},
    {L"Last 1 year", {L"Último año", L"Dernière année", L"Letztes Jahr", L"Ultimo anno"}},
    {L"Last 3 months", {L"Últimos 3 meses", L"3 derniers mois", L"Letzte 3 Monate", L"Ultimi 3 mesi"}},
    {L"Last 30 days", {L"Últimos 30 días", L"30 derniers jours", L"Letzte 30 Tage", L"Ultimi 30 giorni"}},
    {L"Last 7 days", {L"Últimos 7 días", L"7 derniers jours", L"Letzte 7 Tage", L"Ultimi 7 giorni"}},
    {L"Last year", {L"Último año", L"Dernière année", L"Letztes Jahr", L"Ultimo anno"}},
    {L"Light / dark theme", {L"Tema claro / oscuro", L"Thème clair / sombre", L"Helles / dunkles Design", L"Tema chiaro / scuro"}},
    {L"Longest total time first", {L"Mayor tiempo total primero", L"Temps total le plus long d'abord", L"Längste Gesamtzeit zuerst", L"Tempo totale più lungo prima"}},
    {L"MARKERS", {L"MARCADORES", L"MARQUEURS", L"MARKER", L"MARCATORI"}},
    {L"Mark", {L"Marcar", L"Marquer", L"Markieren", L"Segna"}},
    {L"Mark a marker", {L"Poner un marcador", L"Placer un marqueur", L"Marker setzen", L"Metti un marcatore"}},
    {L"Mini mode (always on top)", {L"Modo mini (siempre visible)", L"Mode mini (toujours au premier plan)", L"Mini-Modus (immer im Vordergrund)", L"Modalità mini (sempre in primo piano)"}},
    {L"New session", {L"Nueva sesión", L"Nouvelle session", L"Neue Sitzung", L"Nuova sessione"}},
    {L"No file chosen yet", {L"Ningún archivo elegido", L"Aucun fichier choisi", L"Noch keine Datei gewählt", L"Nessun file scelto"}},
    {L"No markers recorded yet.", {L"Aún no hay marcadores.", L"Aucun marqueur pour le moment.", L"Noch keine Marker.", L"Nessun marcatore ancora."}},
    {L"No sessions yet. Create a session to start ranking your study time.", {L"Aún no hay sesiones. Crea una para empezar a clasificar tu tiempo de estudio.", L"Aucune session pour le moment. Créez-en une pour classer votre temps d'étude.", L"Noch keine Sitzungen. Erstelle eine, um deine Lernzeit zu ranken.", L"Nessuna sessione ancora. Creane una per classificare il tuo tempo di studio."}},
    {L"No sessions yet. Create one in the study session pill above the modes.", {L"Aún no hay sesiones. Crea una en el botón de sesión sobre los modos.", L"Aucune session. Créez-en une dans le bouton de session au-dessus des modes.", L"Noch keine Sitzungen. Erstelle eine über die Sitzungs-Schaltfläche über den Modi.", L"Nessuna sessione ancora. Creane una nel pulsante sessione sopra le modalità."}},
    {L"On the break, actually rest: stand up, water, look away from the screen.", {L"En el descanso, descansa de verdad: levántate, agua, mira lejos de la pantalla.", L"Pendant la pause, reposez-vous vraiment : levez-vous, buvez de l'eau, regardez loin de l'écran.", L"In der Pause wirklich erholen: aufstehen, Wasser, weg vom Bildschirm schauen.", L"Nella pausa riposa davvero: alzati, bevi acqua, guarda lontano dallo schermo."}},
    {L"PAUSED", {L"PAUSADO", L"EN PAUSE", L"PAUSIERT", L"IN PAUSA"}},
    {L"Pause", {L"Pausar", L"Pause", L"Pause", L"Pausa"}},
    {L"Pick a session above the modes", {L"Elige una sesión sobre los modos", L"Choisissez une session au-dessus des modes", L"Sitzung über den Modi wählen", L"Scegli una sessione sopra le modalità"}},
    {L"Pick a wav, mp3, ogg, m4a or flac file.", {L"Elige un archivo wav, mp3, ogg, m4a o flac.", L"Choisissez un fichier wav, mp3, ogg, m4a ou flac.", L"Wähle eine wav-, mp3-, ogg-, m4a- oder flac-Datei.", L"Scegli un file wav, mp3, ogg, m4a o flac."}},
    {L"Pick one task before starting; write it down.", {L"Elige una tarea antes de empezar; anótala.", L"Choisissez une tâche avant de commencer ; notez-la.", L"Wähle eine Aufgabe vor dem Start; schreib sie auf.", L"Scegli un compito prima di iniziare; scrivilo."}},
    {L"Playful", {L"Divertido", L"Ludique", L"Verspielt", L"Divertente"}},
    {L"READY", {L"LISTO", L"PRÊT", L"BEREIT", L"PRONTO"}},
    {L"RUNNING", {L"EN MARCHA", L"EN COURS", L"LÄUFT", L"IN CORSO"}},
    {L"Ranking (trophy)", {L"Ranking (trofeo)", L"Classement (trophée)", L"Ranking (Pokal)", L"Classifica (trofeo)"}},
    {L"Rename session", {L"Renombrar sesión", L"Renommer la session", L"Sitzung umbenennen", L"Rinomina sessione"}},
    {L"Reset", {L"Poner a cero", L"Réinitialiser", L"Zurücksetzen", L"Azzera"}},
    {L"Reset the cycle", {L"Reiniciar el ciclo", L"Réinitialiser le cycle", L"Zyklus zurücksetzen", L"Azzera il ciclo"}},
    {L"Restart", {L"Reiniciar", L"Redémarrer", L"Neu starten", L"Riavvia"}},
    {L"Restart the countdown", {L"Reiniciar la cuenta atrás", L"Redémarrer le compte à rebours", L"Countdown neu starten", L"Riavvia il conto alla rovescia"}},
    {L"Restart the phase", {L"Reiniciar la fase", L"Redémarrer la phase", L"Phase neu starten", L"Riavvia la fase"}},
    {L"Resume", {L"Continuar", L"Reprendre", L"Fortsetzen", L"Riprendi"}},
    {L"SESSIONS", {L"SESIONES", L"SESSIONS", L"SITZUNGEN", L"SESSIONI"}},
    {L"STOPWATCH", {L"CRONÓMETRO", L"CHRONOMÈTRE", L"STOPPUHR", L"CRONOMETRO"}},
    {L"Save", {L"Guardar", L"Enregistrer", L"Speichern", L"Salva"}},
    {L"Session name, e.g. Mathematics", {L"Nombre de la sesión, ej. Matemáticas", L"Nom de la session, ex. Mathématiques", L"Sitzungsname, z. B. Mathematik", L"Nome sessione, es. Matematica"}},
    {L"Session pill", {L"Botón de sesión", L"Bouton de session", L"Sitzungs-Schaltfläche", L"Pulsante sessione"}},
    {L"Session ranking", {L"Ranking de sesiones", L"Classement des sessions", L"Sitzungs-Ranking", L"Classifica sessioni"}},
    {L"Session time is not cleared when you reset the clock. The only way to clear it is by deleting the type.", {L"El tiempo de la sesión no se borra al poner el reloj a cero. La única forma de borrarlo es eliminar el tipo.", L"Le temps de session n'est pas effacé lorsque vous remettez l'horloge à zéro. La seule façon de l'effacer est de supprimer le type.", L"Die Sitzungszeit wird nicht gelöscht, wenn du die Uhr zurücksetzt. Die einzige Möglichkeit, sie zu löschen, ist das Löschen des Typs.", L"Il tempo della sessione non viene cancellato quando azzeri l'orologio. L'unico modo per cancellarlo è eliminare il tipo."}},
    {L"Sessions organize your study time by subject, like Mathematics or Biology.", {L"Las sesiones organizan tu tiempo de estudio por materia, como Matemáticas o Biología.", L"Les sessions organisent votre temps d'étude par matière, comme les mathématiques ou la biologie.", L"Sitzungen ordnen deine Lernzeit nach Fach, etwa Mathematik oder Biologie.", L"Le sessioni organizzano il tempo di studio per materia, come Matematica o Biologia."}},
    {L"Skip", {L"Saltar", L"Passer", L"Überspringen", L"Salta"}},
    {L"Skip to the next phase", {L"Saltar a la siguiente fase", L"Passer à la phase suivante", L"Zur nächsten Phase springen", L"Salta alla fase successiva"}},
    {L"Sound", {L"Sonido", L"Son", L"Ton", L"Suono"}},
    {L"Space", {L"Espacio", L"Espace", L"Leertaste", L"Spazio"}},
    {L"Space / Enter", {L"Espacio / Enter", L"Espace / Entrée", L"Leertaste / Enter", L"Spazio / Invio"}},
    {L"Start", {L"Iniciar", L"Démarrer", L"Start", L"Avvia"}},
    {L"Start / pause", {L"Iniciar / pausar", L"Démarrer / pause", L"Start / Pause", L"Avvia / pausa"}},
    {L"Start / pause / stop the alarm", {L"Iniciar / pausar / parar la alarma", L"Démarrer / pause / arrêter l'alarme", L"Start / Pause / Alarm stoppen", L"Avvia / pausa / ferma l'allarme"}},
    {L"Starts", {L"Inicios", L"Démarrages", L"Starts", L"Avvii"}},
    {L"Stop alarm", {L"Parar alarma", L"Arrêter l'alarme", L"Alarm stoppen", L"Ferma allarme"}},
    {L"Stopwatch", {L"Cronómetro", L"Chronomètre", L"Stoppuhr", L"Cronometro"}},
    {L"Study session:", {L"Sesión de estudio:", L"Session d'étude :", L"Lernsitzung:", L"Sessione di studio:"}},
    {L"Study session: ", {L"Sesión de estudio: ", L"Session d'étude : ", L"Lernsitzung: ", L"Sessione di studio: "}},
    {L"Switch field", {L"Cambiar de campo", L"Changer de champ", L"Feld wechseln", L"Cambia campo"}},
    {L"Switch sessions anytime in the pill above the modes.", {L"Cambia de sesión cuando quieras en el botón sobre los modos.", L"Changez de session à tout moment dans le bouton au-dessus des modes.", L"Wechsle Sitzungen jederzeit über die Schaltfläche über den Modi.", L"Cambia sessione quando vuoi nel pulsante sopra le modalità."}},
    {L"TIME IS UP", {L"TIEMPO AGOTADO", L"TEMPS ÉCOULÉ", L"ZEIT UM", L"TEMPO SCADUTO"}},
    {L"TIMER", {L"TEMPORIZADOR", L"MINUTEUR", L"TIMER", L"TIMER"}},
    {L"That file could not be copied — using Classic.", {L"Ese archivo no se pudo copiar: se usa Clásico.", L"Ce fichier n'a pas pu être copié — Classique utilisé.", L"Diese Datei konnte nicht kopiert werden — Klassisch wird verwendet.", L"Quel file non è stato copiato: uso Classico."}},
    {L"That file could not be played — using Classic.", {L"Ese archivo no se pudo reproducir: se usa Clásico.", L"Ce fichier n'a pas pu être lu — Classique utilisé.", L"Diese Datei konnte nicht abgespielt werden — Klassisch wird verwendet.", L"Quel file non è stato riprodotto: uso Classico."}},
    {L"The trophy button next to the ? ranks sessions by total time, with today's time and starts (each Start / Resume press counts one).", {L"El botón de trofeo junto al ? clasifica las sesiones por tiempo total, con el tiempo de hoy y los inicios (cada Iniciar / Continuar cuenta uno).", L"Le bouton trophée à côté du ? classe les sessions par temps total, avec le temps du jour et les démarrages (chaque Démarrer / Reprendre compte).", L"Die Pokal-Schaltfläche neben dem ? rankt Sitzungen nach Gesamtzeit, mit heutiger Zeit und Starts (jeder Start / Fortsetzen zählt).", L"Il pulsante trofeo accanto al ? classifica le sessioni per tempo totale, con tempo di oggi e avvii (ogni Avvia / Riprendi conta uno)."}},
    {L"The trophy button opens the ranking: total time, today's time and starts (how many times you pressed Start) for each session. Export there saves the sessions as CSV.", {L"El botón de trofeo abre el ranking: tiempo total, tiempo de hoy e inicios de cada sesión. Exportar ahí guarda las sesiones en CSV.", L"Le bouton trophée ouvre le classement : temps total, temps du jour et démarrages de chaque session. Exporter y enregistre les sessions en CSV.", L"Die Pokal-Schaltfläche öffnet das Ranking: Gesamtzeit, heutige Zeit und Starts jeder Sitzung. Exportieren speichert dort die Sitzungen als CSV.", L"Il pulsante trofeo apre la classifica: tempo totale, tempo di oggi e avvii di ogni sessione. Esporta lì salva le sessioni in CSV."}},
    {L"Timer", {L"Temporizador", L"Minuteur", L"Timer", L"Timer"}},
    {L"Toggle the alarm, pick its sound", {L"Alarma y su sonido", L"Alarme et son son", L"Alarm und Ton wählen", L"Allarme e suo suono"}},
    {L"Total", {L"Total", L"Total", L"Gesamt", L"Totale"}},
    {L"Total, today, starts, Export", {L"Total, hoy, inicios, Exportar", L"Total, aujourd'hui, démarrages, Exporter", L"Gesamt, heute, Starts, Exportieren", L"Totale, oggi, avvii, Esporta"}},
    {L"Type focus / break minutes", {L"Minutos de enfoque / descanso", L"Minutes concentration / pause", L"Fokus- / Pausenminuten", L"Minuti concentrazione / pausa"}},
    {L"Type the duration in the fields", {L"Duración en los campos", L"Durée dans les champs", L"Dauer in die Felder", L"Durata nei campi"}},
    {L"What are sessions?", {L"¿Qué son las sesiones?", L"Que sont les sessions ?", L"Was sind Sitzungen?", L"Cosa sono le sessioni?"}},
    {L"What is Pomodoro?", {L"¿Qué es Pomodoro?", L"Qu'est-ce que Pomodoro ?", L"Was ist Pomodoro?", L"Cos'è il Pomodoro?"}},
    {L"With a session selected, all study time counts for it: stopwatch, timer and Pomodoro focus.", {L"Con una sesión elegida, todo el tiempo de estudio cuenta para ella: cronómetro, temporizador y enfoque Pomodoro.", L"Avec une session choisie, tout le temps d'étude compte pour elle : chronomètre, minuteur et concentration Pomodoro.", L"Mit gewählter Sitzung zählt alle Lernzeit dafür: Stoppuhr, Timer und Pomodoro-Fokus.", L"Con una sessione scelta, tutto il tempo di studio conta per lei: cronometro, timer e concentrazione Pomodoro."}},
    {L"Work in focused blocks: 25 minutes of full focus, then a 5-minute break.", {L"Trabaja en bloques de enfoque: 25 minutos de concentración total, luego 5 de descanso.", L"Travaillez en blocs concentrés : 25 minutes de concentration totale, puis 5 minutes de pause.", L"Arbeite in Fokusblöcken: 25 Minuten volle Konzentration, dann 5 Minuten Pause.", L"Lavora in blocchi concentrati: 25 minuti di concentrazione totale, poi 5 minuti di pausa."}},
    {L"break minutes", {L"minutos de descanso", L"minutes de pause", L"Pausenminuten", L"minuti di pausa"}},
    {L"counts nothing", {L"no cuenta nada", L"ne compte rien", L"zählt nichts", L"non conta nulla"}},
    {L"focus minutes", {L"minutos de enfoque", L"minutes de concentration", L"Fokusminuten", L"minuti di concentrazione"}},
    {L"hours", {L"horas", L"heures", L"Stunden", L"ore"}},
    {L"minutes", {L"minutos", L"minutes", L"Minuten", L"minuti"}},
    {L"seconds", {L"segundos", L"secondes", L"Sekunden", L"secondi"}},
    {L"today ", {L"hoy ", L"aujourd'hui ", L"heute ", L"oggi "}},
    {L"“%1” and its recorded time will be removed.", {L"«%1» y su tiempo registrado se eliminarán.", L"« %1 » et son temps enregistré seront supprimés.", L"„%1“ und die aufgezeichnete Zeit werden entfernt.", L"«%1» e il suo tempo registrato verranno rimossi."}},
    {L"“%s” and its recorded time will be removed.", {L"«%s» y su tiempo registrado se eliminarán.", L"« %s » et son temps enregistré seront supprimés.", L"„%s“ und die aufgezeichnete Zeit werden entfernt.", L"«%s» e il suo tempo registrato verranno rimossi."}},
    {L"↑ ↓ / wheel", {L"↑ ↓ / rueda", L"↑ ↓ / molette", L"↑ ↓ / Rad", L"↑ ↓ / rotella"}},
};
static const wchar_t* T(const wchar_t* en, const wchar_t* pt) {
    if (g_lang == UI_EN) return en;
    if (g_lang == UI_PT) return pt;
    if (g_lang < UI_ES || g_lang >= UI_LANG_COUNT) return en;
    int lo = 0, hi = (int)(sizeof(kTrans) / sizeof(kTrans[0])) - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        int cmp = wcscmp(en, kTrans[mid].en);
        if (cmp == 0) return kTrans[mid].tr[g_lang - UI_ES];
        if (cmp < 0) hi = mid - 1;
        else lo = mid + 1;
    }
    return en;
}

static int DetectSystemLang() {
    switch (PRIMARYLANGID(GetUserDefaultUILanguage())) {
        case LANG_PORTUGUESE: return UI_PT;
        case LANG_SPANISH: return UI_ES;
        case LANG_FRENCH: return UI_FR;
        case LANG_GERMAN: return UI_DE;
        case LANG_ITALIAN: return UI_IT;
        default: return UI_EN;
    }
}

static int ParseLangValue(const std::wstring& raw, int fallback) {
    std::wstring val = raw;
    while (!val.empty() &&
           (val.back() == L'\r' || val.back() == L' ' ||
            val.back() == L'\t'))
        val.pop_back();
    for (int i = 0; i < UI_LANG_COUNT; ++i)
        if (val == kLangStateValues[i]) return i;
    return fallback;
}
static bool g_running = false;
static long long g_accumMs = 0;
static Clock::time_point g_steadyStart;
static std::vector<long long> g_laps;

static std::vector<std::wstring> g_lapSessions;
static int g_markerCopyHover = -1;
static int g_markerCopyPressed = -1;
static int g_markerCopiedIdx = -1;
static long long g_markerCopiedUntilMs = 0;
static bool g_rankingExportOpen = false;
static int g_chartPeriod = 0;
static bool g_chartPeriodOpen = false;

static int g_chartTipBar = -1, g_chartTipSess = -1;
static float g_chartTipX = 0, g_chartTipY = 0;
static bool g_chartTipPinned = false;
static void SessChartTipClear();
static float g_scale = 1.0f;
static float g_baseScale = 1.0f;
static bool g_fullscreen = false;
static RECT g_preFullRect = {0, 0, 0, 0};
static RECT g_preFullNormalRect = {0, 0, 0, 0};
static bool g_preFullMaximized = false;
static bool g_mini = false;
static RECT g_preMiniNormalRect = {0, 0, 0, 0};
static bool g_preMiniMaximized = false;
static bool g_preMiniFullscreen = false;
static int g_miniSavedX = 0, g_miniSavedY = 0;
static bool g_hasMiniPos = false;
static float g_scrollPx = 0.0f;
static RECT g_savedRect = {0, 0, 0, 0};
static bool g_hasSavedRect = false;
static long long g_lastSaveMs = 0;

enum AppMode { MODE_STOPWATCH = 0, MODE_TIMER = 1, MODE_POMODORO = 2 };
enum PomoPhase { PHASE_FOCUS = 0, PHASE_BREAK = 1, PHASE_LONG_BREAK = 2 };
static int g_mode = MODE_STOPWATCH;
static long long g_timerDurationMs = 25LL * 60 * 1000;
static long long g_timerRemainingMs = 25LL * 60 * 1000;
static bool g_timerRunning = false;
static Clock::time_point g_timerSteadyStart;
static bool g_timerFinished = false;
static bool g_alarmOn = true;
static int g_alarmSound = 0;
static std::wstring g_alarmCustomFile;
static bool g_soundOpen = false;
static bool g_alarmRinging = false;
static bool g_flashPhase = false;
static long long g_lastFlashMs = 0;
static int g_selectedField = 1;
static bool g_fieldFresh = true;
static int g_pomoFocusMin = 25, g_pomoBreakMin = 5;
static int g_pomoPhase = PHASE_FOCUS, g_pomoCycle = 1;
static long long g_pomoRemainingMs = 25LL * 60 * 1000;
static bool g_pomoRunning = false;
static Clock::time_point g_pomoSteadyStart;
static int g_pomoSelectedField = 0;
static bool g_pomoFieldFresh = true;
static bool g_pomoInfoOpen = false;
static std::atomic<bool> g_alarmStop{false};
static std::atomic<bool> g_alarmPlaying{false};
static std::atomic<int> g_alarmGen{0};
static std::atomic<bool> g_alarmPreview{false};
static std::atomic<bool> g_alarmCustomInvalid{false};

static long long EpochMs();

static int g_transFromMode = -1;
static long long g_transStartMs = 0;
static HBITMAP g_transOldBmp = nullptr;
static HDC g_transOldDC = nullptr;
static HBITMAP g_transNewBmp = nullptr;
static HDC g_transNewDC = nullptr;
static bool g_transNewReady = false;
static int g_transOldW = 0, g_transOldH = 0;
static bool g_transTimerRes = false, g_hoverTimerRes = false;
static void TransCleanup();
static bool g_poppinsLoaded = false;
static bool g_chakraLoaded = false;

static PrivateFontCollection* g_privateFonts = nullptr;
static FontFamily *g_famPoppins = nullptr, *g_famPoppinsSemi = nullptr,
                  *g_famPoppinsMedium = nullptr, *g_famChakra = nullptr;
static float TransEase() {
    if (g_transFromMode < 0) return 1.0f;
    float p = (float)(EpochMs() - g_transStartMs) / 220.0f;
    p = std::max(0.0f, std::min(p, 1.0f));
    float q = 1.0f - p;
    return 1.0f - q * q * q;
}
static HDC g_memDC = nullptr;
static HBITMAP g_memBmp = nullptr;
static HBITMAP g_memOld = nullptr;
static int g_memW = 0, g_memH = 0;

enum BtnId {
    BTN_NONE = 0, BTN_THEME, BTN_MIN, BTN_CLOSE,
    BTN_LAP, BTN_MAIN, BTN_RESTART, BTN_RESET,
    BTN_CLEAR_LAPS, BTN_MAX, BTN_GITHUB,
    BTN_MODE_SW, BTN_MODE_TIMER, BTN_ALARM_TOGGLE, BTN_SOUND,
    BTN_FIELD_H, BTN_FIELD_M, BTN_FIELD_S, BTN_HELP, BTN_HELP_CLOSE, BTN_LANG,
    BTN_MODE_POMO, BTN_SKIP, BTN_POMO_FIELD_FOCUS, BTN_POMO_FIELD_BREAK,
    BTN_POMO_INFO, BTN_POMO_INFO_CLOSE, BTN_SESSION_PILL, BTN_RANKING,
    BTN_SOUND_CLOSE, BTN_SOUND_CHOOSE,
    BTN_SOUND_ROW0, BTN_SOUND_ROW1, BTN_SOUND_ROW2, BTN_SOUND_ROW3,
    BTN_SOUND_ROW4,
    BTN_SOUND_PLAY0, BTN_SOUND_PLAY1, BTN_SOUND_PLAY2, BTN_SOUND_PLAY3,
    BTN_SOUND_PLAY4, BTN_MARKER_COPY, BTN_SESSION_INFO,
    BTN_LANG_ITEM0, BTN_LANG_ITEM1, BTN_LANG_ITEM2, BTN_LANG_ITEM3,
    BTN_LANG_ITEM4, BTN_LANG_ITEM5,
    BTN_MINI, BTN_MINI_PLAY, BTN_MINI_EXIT, BTN_MINI_CLOSE
};
static bool g_helpOpen = false;
static float g_helpScroll = 0;
static float g_infoScroll = 0;
static float g_pomoInfoScroll = 0;
static int g_hoverBtn = BTN_NONE;

static float g_btnAmt[64] = {};
static long long g_hoverLastMs = 0;
static void KickHoverAnim() {
    if (!g_hwnd) return;
    if (!g_hoverTimerRes) { timeBeginPeriod(1); g_hoverTimerRes = true; }
    SetTimer(g_hwnd, 3, 16, nullptr);
}
static int g_pressedBtn = BTN_NONE;
static bool g_trackingMouse = false;

struct Palette {
    Color bg, surface, border, text, secondary, tertiary;
    Color primaryBg, primaryText, primaryHover, track, dot, hoverBg;
    Color green, red;
};
static Palette GetPalette() {
    Palette p;
    if (g_dark) {
        p.bg = Color(255, 0, 0, 0);
        p.surface = Color(255, 10, 10, 10);
        p.border = Color(255, 38, 38, 38);
        p.text = Color(255, 237, 237, 237);
        p.secondary = Color(255, 161, 161, 161);
        p.tertiary = Color(255, 115, 115, 115);
        p.primaryBg = Color(255, 237, 237, 237);
        p.primaryText = Color(255, 0, 0, 0);
        p.primaryHover = Color(255, 204, 204, 204);
        p.track = Color(255, 38, 38, 38);
        p.dot = Color(46, 255, 255, 255);
        p.hoverBg = Color(255, 26, 26, 26);
        p.green = Color(255, 80, 227, 194);
        p.red = Color(255, 255, 99, 99);
    } else {
        p.bg = Color(255, 250, 250, 250);
        p.surface = Color(255, 255, 255, 255);
        p.border = Color(255, 234, 234, 234);
        p.text = Color(255, 0, 0, 0);
        p.secondary = Color(255, 102, 102, 102);
        p.tertiary = Color(255, 153, 153, 153);
        p.primaryBg = Color(255, 0, 0, 0);
        p.primaryText = Color(255, 255, 255, 255);
        p.primaryHover = Color(255, 51, 51, 51);
        p.track = Color(255, 234, 234, 234);
        p.dot = Color(30, 0, 0, 0);
        p.hoverBg = Color(255, 245, 245, 245);
        p.green = Color(255, 0, 150, 110);
        p.red = Color(255, 220, 38, 38);
    }
    return p;
}

static long long EpochMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch()).count();
}
static long long ElapsedMs() {
    long long total = g_accumMs;
    if (g_running) {
        total += std::chrono::duration_cast<std::chrono::milliseconds>(
                     Clock::now() - g_steadyStart).count();
    }
    return total < 0 ? 0 : total;
}

static void FormatParts(long long ms, std::wstring& main, std::wstring& centis) {
    long long cs = (ms / 10) % 100;
    long long s = (ms / 1000) % 60;
    long long m = (ms / 60000) % 60;
    long long h = ms / 3600000;
    wchar_t buf[64];
    swprintf(buf, 64, L"%02lld:%02lld:%02lld", h, m, s);
    main = buf;
    swprintf(buf, 64, L".%02lld", cs);
    centis = buf;
}
static std::wstring FormatFull(long long ms) {
    std::wstring a, b;
    FormatParts(ms, a, b);
    return a + b;
}
static bool CopyTextToClipboard(const std::wstring& text) {
    if (!OpenClipboard(g_hwnd)) return false;
    EmptyClipboard();
    size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    bool ok = false;
    if (mem) {
        void* dst = GlobalLock(mem);
        if (dst) {
            memcpy(dst, text.c_str(), bytes);
            GlobalUnlock(mem);
            ok = SetClipboardData(CF_UNICODETEXT, mem) != nullptr;
            if (!ok) GlobalFree(mem);
        } else GlobalFree(mem);
    }
    CloseClipboard();
    return ok;
}

static void CopyMarkerTime(int idx) {
    if (idx < 0 || idx >= (int)g_laps.size()) return;
    long long lapMs = g_laps[idx] - (idx ? g_laps[idx - 1] : 0);
    if (!CopyTextToClipboard(FormatFull(lapMs))) return;
    g_markerCopiedIdx = idx;
    g_markerCopiedUntilMs = EpochMs() + 1000;
    if (g_hwnd) {
        SetTimer(g_hwnd, 4, 1000, nullptr);
        InvalidateRect(g_hwnd, nullptr, FALSE);
    }
}

static long long TimerRemainingMs() {
    if (!g_timerRunning) return g_timerRemainingMs < 0 ? 0 : g_timerRemainingMs;
    long long used = std::chrono::duration_cast<std::chrono::milliseconds>(
                         Clock::now() - g_timerSteadyStart).count();
    long long left = g_timerRemainingMs - used;
    return left < 0 ? 0 : left;
}
static bool TimerExpiredWhileClosed = false;
static long long PomoPhaseDurationMs() {
    int minutes = g_pomoPhase == PHASE_FOCUS ? g_pomoFocusMin
                  : g_pomoPhase == PHASE_BREAK ? g_pomoBreakMin : 15;
    return (long long)minutes * 60 * 1000;
}
static long long PomoRemainingMs() {
    if (!g_pomoRunning) return g_pomoRemainingMs < 0 ? 0 : g_pomoRemainingMs;
    long long used = std::chrono::duration_cast<std::chrono::milliseconds>(
                         Clock::now() - g_pomoSteadyStart).count();
    long long left = g_pomoRemainingMs - used;
    return left < 0 ? 0 : left;
}
static void PomoAdvancePhase() {
    if (g_pomoPhase == PHASE_FOCUS)
        g_pomoPhase = g_pomoCycle >= 4 ? PHASE_LONG_BREAK : PHASE_BREAK;
    else if (g_pomoPhase == PHASE_BREAK) {
        g_pomoCycle = std::min(4, g_pomoCycle + 1);
        g_pomoPhase = PHASE_FOCUS;
    } else {
        g_pomoCycle = 1;
        g_pomoPhase = PHASE_FOCUS;
    }
    g_pomoRemainingMs = PomoPhaseDurationMs();
}

struct Session {
    std::wstring name;
    long long totalMs = 0;
    long long starts = 0;

    std::map<std::string, long long> days;
};
enum SessUi { SESS_NONE = 0, SESS_DROPDOWN, SESS_EDIT,
              SESS_DELETE, SESS_INFO, SESS_RANKING };
static std::vector<Session> g_sessions;
static int g_activeSession = -1;

static bool g_sessionAsk = true;
static long long g_sessLastMs = 0;
static bool g_sessCounting = false;
static int g_sessUi = SESS_NONE;
static int g_sessReturnUi = SESS_NONE;
static int g_editIdx = -1, g_deleteIdx = -1;
static std::wstring g_editText, g_editErrorText;
static bool g_editError = false;
static int g_editCaret = 0, g_editAnchor = 0;
static bool g_editBlink = true, g_editDragging = false;
static int g_sessScroll = 0;
static int g_rankScroll = 0;
static int g_sessHoverKind = 0, g_sessHoverIdx = -2;
static float g_layoutW = 460, g_layoutH = 700;
static void SaveState();
static void ExportSessionsCsv();
static void SessInvalidate() {
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}
static std::string SessWideToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0,
                                nullptr, nullptr);
    std::string out(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &out[0], n, nullptr,
                        nullptr);
    out.resize(n - 1);
    return out;
}
static std::wstring SessUtf8ToWide(const std::string& u) {
    if (u.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, u.c_str(), -1, nullptr, 0);
    std::wstring out(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, u.c_str(), -1, &out[0], n);
    out.resize(n - 1);
    return out;
}
static std::wstring SessEncode(const std::wstring& name) {
    std::string utf8 = SessWideToUtf8(name);
    std::wstring out;
    for (unsigned char c : utf8) {
        bool safe = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                    (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
        if (safe) out += (wchar_t)c;
        else {
            wchar_t buf[8];
            swprintf(buf, 8, L"%%%02X", c);
            out += buf;
        }
    }
    return out;
}
static std::wstring SessDecode(const std::wstring& enc) {
    std::string bytes;
    for (size_t i = 0; i < enc.size(); ++i) {
        if (enc[i] == L'%' && i + 2 < enc.size()) {
            bytes += (char)std::stoi(enc.substr(i + 1, 2), nullptr, 16);
            i += 2;
        } else bytes += (char)enc[i];
    }
    return SessUtf8ToWide(bytes);
}
static std::string SessDayKey(long long epochMs) {
    std::time_t t = (std::time_t)(epochMs / 1000);
    std::tm tmv = *std::localtime(&t);
    char buf[16];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", &tmv);
    return buf;
}
static long long SessTodayMs(const Session& se) {
    auto it = se.days.find(SessDayKey(EpochMs()));
    return it == se.days.end() ? 0 : it->second;
}
static bool SessIsCounting();
static long long SessLiveExtraMs(int idx) {
    if (idx < 0 || idx != g_activeSession || !g_sessCounting ||
        g_sessLastMs <= 0)
        return 0;
    return std::max(0LL, EpochMs() - g_sessLastMs);
}
static long long SessDisplayTotalMs(int idx) {
    return g_sessions[idx].totalMs + SessLiveExtraMs(idx);
}
static long long SessDisplayTodayMs(int idx) {
    return SessTodayMs(g_sessions[idx]) + SessLiveExtraMs(idx);
}

static std::wstring SessFormatMs(long long ms) {
    if (ms < 0) ms = 0;
    wchar_t buf[48];
    swprintf(buf, 48, L"%lldh %02lldm %02llds", ms / 3600000,
             (ms / 60000) % 60, (ms / 1000) % 60);
    return buf;
}
static std::wstring SessStartsText(long long starts) {
    static const wchar_t* const kStarts[UI_LANG_COUNT][2] = {
        {L"%lld start", L"%lld starts"},
        {L"%lld in\u00edcio", L"%lld in\u00edcios"},
        {L"%lld inicio", L"%lld inicios"},
        {L"%lld d\u00e9marrage", L"%lld d\u00e9marrages"},
        {L"%lld Start", L"%lld Starts"},
        {L"%lld avvio", L"%lld avvii"},
    };
    wchar_t buf[48];
    swprintf(buf, 48, kStarts[LangIdx()][starts == 1 ? 0 : 1], starts);
    return buf;
}
static bool SessIsCounting() {
    return g_running || g_timerRunning ||
           (g_pomoRunning && g_pomoPhase == PHASE_FOCUS);
}
static void SessCreditInterval(long long startMs, long long endMs, int idx) {
    if (idx < 0 || idx >= (int)g_sessions.size() || endMs <= startMs) return;
    Session& se = g_sessions[idx];
    long long cur = startMs;
    while (cur < endMs) {
        std::time_t t = (std::time_t)(cur / 1000);
        std::tm tmv = *std::localtime(&t);
        tmv.tm_hour = 0; tmv.tm_min = 0; tmv.tm_sec = 0;
        tmv.tm_mday += 1;
        long long nextMid = (long long)std::mktime(&tmv) * 1000;
        long long segEnd = std::min(endMs, nextMid);
        long long add = segEnd - cur;
        se.totalMs += add;
        se.days[SessDayKey(cur)] += add;
        cur = segEnd;
    }
}

static void SessSync() {
    long long now = EpochMs();
    if (g_sessLastMs > 0 && g_sessCounting && g_activeSession >= 0)
        SessCreditInterval(g_sessLastMs, now, g_activeSession);
    g_sessLastMs = now;
    g_sessCounting = SessIsCounting();
}
static void SelectSession(int idx) {
    SessSync();
    g_activeSession = idx;
    g_sessLastMs = EpochMs();
    g_sessCounting = SessIsCounting();
    SaveState();
    SessInvalidate();
}

static void SessNoteStart() {
    if (g_activeSession >= 0 &&
        g_activeSession < (int)g_sessions.size())
        ++g_sessions[g_activeSession].starts;
}
static int SessFind(const std::wstring& name) {
    for (int i = 0; i < (int)g_sessions.size(); ++i)
        if (_wcsicmp(g_sessions[i].name.c_str(), name.c_str()) == 0)
            return i;
    return -1;
}
static std::wstring ActiveSessionName() {
    return g_activeSession >= 0 &&
                   g_activeSession < (int)g_sessions.size()
               ? g_sessions[g_activeSession].name
                                : T(L"Free", L"Livre");
}

static std::wstring MarkerSessionLabel(int i) {
    if (i < 0 || i >= (int)g_lapSessions.size()) return L"";
    const std::wstring& v = g_lapSessions[(size_t)i];
    if (v == L"*") return T(L"Free", L"Livre");
    return v;
}
static int SessListCount() { return (int)g_sessions.size() + 1; }
static RectF SessPanelRect(const RectF& pill, float s) {
    int rows = std::min(SessListCount() + 1, 7);
    float pw = std::min(392 * s, g_layoutW - 32 * s);
    float ph = rows * 44 * s + 16 * s;
    float y = pill.GetBottom() + 6 * s;
    if (y + ph > g_layoutH - 12 * s) y = g_layoutH - 12 * s - ph;
    return RectF((g_layoutW - pw) / 2, y, pw, ph);
}
static RectF SessRowRect(const RectF& panel, int row, float s) {

    return RectF(panel.X + 8 * s,
                 panel.Y + 8 * s + (row - g_sessScroll) * 44 * s,
                 panel.Width - 16 * s, 40 * s);
}
static RectF SessCardRect(float wMax, float hgt, float s) {
    float cw = std::min(wMax * s, g_layoutW - 40 * s);
    float ch = std::min(hgt * s, g_layoutH - 40 * s);
    return RectF((g_layoutW - cw) / 2, (g_layoutH - ch) / 2, cw, ch);
}

static float SessModalScale(float s) {
    return std::min(s, g_baseScale * 1.15f);
}
static RectF SessCardRectScaled(float wMax, float hgt, float ms, float s) {
    float cw = std::min(wMax * ms, g_layoutW - 32 * s);
    float ch = std::min(hgt * ms, g_layoutH - 32 * s);
    return RectF((g_layoutW - cw) / 2, (g_layoutH - ch) / 2, cw, ch);
}

static std::vector<int> SessRankingOrder() {
    std::vector<int> order;
    for (int i = 0; i < (int)g_sessions.size(); ++i) order.push_back(i);
    std::sort(order.begin(), order.end(), [](int a, int b) {
        const Session& sa = g_sessions[a];
        const Session& sb = g_sessions[b];
        long long tota = SessDisplayTotalMs(a), totb = SessDisplayTotalMs(b);
        if (tota != totb) return tota > totb;
        long long ta = SessDisplayTodayMs(a), tb = SessDisplayTodayMs(b);
        if (ta != tb) return ta > tb;
        return _wcsicmp(sa.name.c_str(), sb.name.c_str()) < 0;
    });
    return order;
}

static float SessRankingCardWidth(float s) {
    return std::min(920.0f * SessModalScale(s), g_layoutW * 0.90f);
}
static bool SessRankingTwoColWidth(float width, float s) {
    return width >= 720.0f * SessModalScale(s);
}
static bool SessRankingTwoCol(const RectF& card, float s) {
    return SessRankingTwoColWidth(card.Width, s);
}

static float SessRankingLeftContentH(int vis) {
    return vis > 0 ? vis * 62.0f + 60.0f : 132.0f;
}

static float SessRankingHeightWithPlot(float s, int vis, float plotH) {
    bool two = SessRankingTwoColWidth(SessRankingCardWidth(s), s);
    float leftH = SessRankingLeftContentH(vis);
    float rightH = plotH + 98.0f;
    float base = 84.0f +
                 (two ? std::max(leftH, rightH) : leftH + 18.0f + rightH) +
                 24.0f;
    if (vis > 0 && g_rankingExportOpen) {

        float sectionY = two ? 84.0f : 84.0f + leftH + 18.0f;
        float exportBottom = sectionY + 42.0f + plotH + 16.0f + 40.0f;
        base = std::max(base, exportBottom + 6.0f + 46.0f + 18.0f);
    }
    return base;
}
static float SessRankingPlotHeightFor(float s, int vis) {
    bool two = SessRankingTwoColWidth(SessRankingCardWidth(s), s);
    float desired =
        two ? std::max(220.0f,
                       std::min(320.0f,
                                SessRankingLeftContentH(vis) - 98.0f))
            : 150.0f;
    float availMs = (g_layoutH - 32.0f * s) / SessModalScale(s);
    float excess =
        SessRankingHeightWithPlot(s, vis, desired) - availMs;
    if (excess <= 0) return desired;
    return std::max(two ? 150.0f : 96.0f, desired - excess);
}
static float SessRankingHeight(float s, int vis) {
    return SessRankingHeightWithPlot(
        s, vis, SessRankingPlotHeightFor(s, vis));
}
static int SessRankingVisible(float s) {
    if (g_sessions.empty()) return 0;
    float ms = SessModalScale(s);
    bool two = SessRankingTwoColWidth(SessRankingCardWidth(s), s);
    int vis = std::min((int)g_sessions.size(), two ? 7 : 6);
    while (vis > 1 && SessRankingHeight(s, vis) * ms > g_layoutH - 32 * s)
        --vis;
    return vis;
}
static RectF SessRankingCard(float s) {
    float ms = SessModalScale(s);
    float cw = SessRankingCardWidth(s);
    float ch = std::min(SessRankingHeight(s, SessRankingVisible(s)) * ms,
                        g_layoutH - 32.0f * s);
    return RectF((g_layoutW - cw) / 2, (g_layoutH - ch) / 2, cw, ch);
}
static RectF SessRankingCloseRect(const RectF& card, float s) {
    float ms = SessModalScale(s);
    return RectF(card.GetRight() - 24 * ms - 32 * ms, card.Y + 18 * ms,
                 32 * ms, 32 * ms);
}

static RectF SessRankingLeftRect(const RectF& card, float s) {
    float ms = SessModalScale(s);
    float innerW = card.Width - 48 * ms;
    float w = SessRankingTwoCol(card, s) ? (innerW - 32 * ms) * 0.52f
                                         : innerW;
    return RectF(card.X + 24 * ms, card.Y + 84 * ms, w,
                 SessRankingLeftContentH(SessRankingVisible(s)) * ms);
}
static float SessRankingSectionY(const RectF& card, float s) {
    float ms = SessModalScale(s);
    if (SessRankingTwoCol(card, s)) return card.Y + 84 * ms;
    return card.Y +
           (84.0f + SessRankingLeftContentH(SessRankingVisible(s)) +
            18.0f) *
               ms;
}
static float SessRankingPlotHeight(const RectF& card, float s) {
    (void)card;
    return SessRankingPlotHeightFor(s, SessRankingVisible(s));
}

static RectF SessRankingRightRect(const RectF& card, float s) {
    float ms = SessModalScale(s);
    float sectionY = SessRankingSectionY(card, s);
    float h = (SessRankingPlotHeight(card, s) + 98.0f) * ms;
    if (SessRankingTwoCol(card, s)) {
        float x = SessRankingLeftRect(card, s).GetRight() + 32 * ms;
        return RectF(x, sectionY, card.GetRight() - 24 * ms - x, h);
    }
    return RectF(card.X + 24 * ms, sectionY, card.Width - 48 * ms, h);
}
static RectF SessRankingPlotRect(const RectF& card, float s) {
    float ms = SessModalScale(s);
    RectF right = SessRankingRightRect(card, s);
    return RectF(right.X, SessRankingSectionY(card, s) + 42 * ms,
                 right.Width, SessRankingPlotHeight(card, s) * ms);
}
static RectF SessRankingRow(const RectF& card, int row, float s) {
    float ms = SessModalScale(s);
    RectF left = SessRankingLeftRect(card, s);
    return RectF(left.X, left.Y + (row - g_rankScroll) * 62 * ms,
                 left.Width, 56 * ms);
}

static RectF SessRankingTotalRect(const RectF& card, float s) {
    float ms = SessModalScale(s);
    RectF left = SessRankingLeftRect(card, s);
    int vis = SessRankingVisible(s);
    return RectF(left.X, left.Y + (vis * 62.0f + 4.0f) * ms, left.Width,
                 56 * ms);
}
static RectF SessRankingExportRect(const RectF& card, float s) {
    float ms = SessModalScale(s);
    RectF right = SessRankingRightRect(card, s);
    float bw = std::min(184 * ms, right.Width);
    return RectF(right.X + (right.Width - bw) / 2,
                 SessRankingSectionY(card, s) +
                     (42.0f + SessRankingPlotHeight(card, s) + 16.0f) * ms,
                 bw, 40 * ms);
}

static RectF SessRankingExportMenuRect(const RectF& card, float s) {
    float ms = SessModalScale(s);
    RectF btn = SessRankingExportRect(card, s);
    return RectF(btn.X, btn.GetBottom() + 6 * ms, btn.Width, 46 * ms);
}
static RectF SessRankingExportItemRect(const RectF& card, float s) {
    float ms = SessModalScale(s);
    RectF menu = SessRankingExportMenuRect(card, s);
    return RectF(menu.X + 4 * ms, menu.Y + 4 * ms,
                 menu.Width - 8 * ms, menu.Height - 8 * ms);
}

static RectF SessRankingPeriodRect(const RectF& card, float s) {
    float ms = SessModalScale(s);
    RectF right = SessRankingRightRect(card, s);
    float bw = std::min(156 * ms, right.Width);
    return RectF(right.GetRight() - bw, SessRankingSectionY(card, s), bw,
                 30 * ms);
}
static RectF SessRankingPeriodMenuRect(const RectF& card, float s) {
    float ms = SessModalScale(s);
    RectF btn = SessRankingPeriodRect(card, s);
    return RectF(btn.X, btn.GetBottom() + 6 * ms, btn.Width, 152 * ms);
}
static RectF SessRankingPeriodItemRect(const RectF& card, float s, int i) {
    float ms = SessModalScale(s);
    RectF menu = SessRankingPeriodMenuRect(card, s);
    return RectF(menu.X + 4 * ms, menu.Y + 4 * ms + i * 36 * ms,
                 menu.Width - 8 * ms, 36 * ms);
}
static const wchar_t* SessChartPeriodLabel(int period) {
    switch (period) {
        case 1: return T(L"Last 30 days", L"Últimos 30 dias");
        case 2: return T(L"Last 3 months", L"Últimos 3 meses");
        case 3: return T(L"Last year", L"Último ano");
        default: return T(L"Last 7 days", L"Últimos 7 dias");
    }
}

struct SessChartBar {
    std::vector<long long> segs;
    long long total = 0;
    std::wstring label;
    bool showLabel = true;
    bool current = false;
};

static long long SessDaysFromCivil(int y, int m, int d) {
    y -= m <= 2;
    long long era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153u * (unsigned)(m + (m > 2 ? -3 : 9)) + 2) / 5 +
                   (unsigned)d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (long long)doe - 719468;
}

static std::vector<SessChartBar> SessChartBars() {
    int n = g_chartPeriod == 1 ? 30 : g_chartPeriod == 2 ? 13
            : g_chartPeriod == 3 ? 12 : 7;
    std::vector<SessChartBar> bars((size_t)n);
    for (auto& b : bars) b.segs.assign(g_sessions.size(), 0);
    std::time_t nowT = (std::time_t)(EpochMs() / 1000);
    std::tm today = *std::localtime(&nowT);
    auto dateDaysAgo = [&](int ago) {
        std::tm tmv = today;
        tmv.tm_mday -= ago;
        tmv.tm_hour = 12; tmv.tm_min = 0; tmv.tm_sec = 0;
        std::mktime(&tmv);
        return tmv;
    };

    static const wchar_t* const kDay[UI_LANG_COUNT][7] = {
        {L"Sun", L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat"},
        {L"Dom", L"Seg", L"Ter", L"Qua", L"Qui", L"Sex", L"S\u00e1b"},
        {L"Dom", L"Lun", L"Mar", L"Mi\u00e9", L"Jue", L"Vie",
         L"S\u00e1b"},
        {L"Dim", L"Lun", L"Mar", L"Mer", L"Jeu", L"Ven", L"Sam"},
        {L"So", L"Mo", L"Di", L"Mi", L"Do", L"Fr", L"Sa"},
        {L"Dom", L"Lun", L"Mar", L"Mer", L"Gio", L"Ven", L"Sab"},
    };
    static const wchar_t* const kMon[UI_LANG_COUNT][12] = {
        {L"J", L"F", L"M", L"A", L"M", L"J", L"J", L"A", L"S", L"O",
         L"N", L"D"},
        {L"J", L"F", L"M", L"A", L"M", L"J", L"J", L"A", L"S", L"O",
         L"N", L"D"},
        {L"E", L"F", L"M", L"A", L"M", L"J", L"J", L"A", L"S", L"O",
         L"N", L"D"},
        {L"J", L"F", L"M", L"A", L"M", L"J", L"J", L"A", L"S", L"O",
         L"N", L"D"},
        {L"J", L"F", L"M", L"A", L"M", L"J", L"J", L"A", L"S", L"O",
         L"N", L"D"},
        {L"G", L"F", L"M", L"A", L"M", L"G", L"L", L"A", L"S", L"O",
         L"N", L"D"},
    };
    for (int i = 0; i < n; ++i) {
        SessChartBar& b = bars[(size_t)i];
        b.current = i == n - 1;
        wchar_t buf[16];
        if (g_chartPeriod == 3) {
            int mon = ((today.tm_mon - (n - 1 - i)) % 12 + 12) % 12;
            b.label = kMon[LangIdx()][mon];
        } else if (g_chartPeriod == 2) {
            std::tm start = dateDaysAgo((n - 1 - i) * 7 + 6);
            swprintf(buf, 16, L"%02d/%02d", start.tm_mday,
                     start.tm_mon + 1);
            b.label = buf;
            b.showLabel = i % 2 == 0;
        } else {
            int ago = n - 1 - i;
            std::tm day = dateDaysAgo(ago);
            if (n == 7) {
                b.label = kDay[LangIdx()][day.tm_wday];
            } else {
                swprintf(buf, 16, L"%02d/%02d", day.tm_mday,
                         day.tm_mon + 1);
                b.label = buf;
                b.showLabel = ago % 5 == 0;
            }
        }
    }
    long long todayDays = SessDaysFromCivil(today.tm_year + 1900,
                                            today.tm_mon + 1,
                                            today.tm_mday);
    for (size_t si = 0; si < g_sessions.size(); ++si) {
        for (const auto& kv : g_sessions[si].days) {
            int y = 0, m = 0, d = 0;
            if (std::sscanf(kv.first.c_str(), "%d-%d-%d", &y, &m, &d) != 3)
                continue;
            int bucket = -1;
            if (g_chartPeriod == 3) {
                int diff = (today.tm_year * 12 + today.tm_mon) -
                           ((y - 1900) * 12 + (m - 1));
                if (diff >= 0 && diff < 12) bucket = 11 - diff;
            } else {
                long long ago = todayDays - SessDaysFromCivil(y, m, d);
                if (ago >= 0) {
                    if (g_chartPeriod == 0 && ago < 7)
                        bucket = 6 - (int)ago;
                    else if (g_chartPeriod == 1 && ago < 30)
                        bucket = 29 - (int)ago;
                    else if (g_chartPeriod == 2 && ago < 91)
                        bucket = 12 - (int)(ago / 7);
                }
            }
            if (bucket >= 0) bars[(size_t)bucket].segs[si] += kv.second;
        }
    }
    if (g_activeSession >= 0 &&
        g_activeSession < (int)g_sessions.size())
        bars.back().segs[(size_t)g_activeSession] +=
            SessLiveExtraMs(g_activeSession);
    for (auto& b : bars)
        for (long long v : b.segs) b.total += v;
    return bars;
}
static std::wstring SessChartFormatMs(long long ms) {
    long long mins = ms / 60000;
    wchar_t buf[32];
    if (mins < 60) swprintf(buf, 32, L"%lldm", mins);
    else if (mins % 60 == 0) swprintf(buf, 32, L"%lldh", mins / 60);
    else swprintf(buf, 32, L"%lldh%02lld", mins / 60, mins % 60);
    return buf;
}
static std::string SessCsvField(const std::wstring& v) {
    std::string out = SessWideToUtf8(v);
    if (out.find_first_of(";\"\n") == std::string::npos) return out;
    std::string esc;
    for (char c : out) {
        if (c == '"') esc += "\"\"";
        else esc += c;
    }
    return "\"" + esc + "\"";
}

static std::string SessSessionsCsv() {
    if (g_sessions.empty()) return "";
    static const char* const kCsvHeader[UI_LANG_COUNT] = {
        "Date;Session;Time;Starts\n",
        "Data;Sess\xC3\xA3o;Tempo;In\xC3\xAD" "cios\n",
        "Fecha;Sesi\xC3\xB3n;Tiempo;Inicios\n",
        "Date;Session;Temps;D\xC3\xA9marrages\n",
        "Datum;Sitzung;Zeit;Starts\n",
        "Data;Sessione;Tempo;Avvii\n",
    };
    std::string out = kCsvHeader[LangIdx()];
    std::map<std::string,
             std::vector<std::pair<std::wstring, long long>>> byDate;
    std::string today = SessDayKey(EpochMs());
    for (size_t i = 0; i < g_sessions.size(); ++i) {
        const Session& se = g_sessions[i];
        for (const auto& kv : se.days) {
            long long ms = kv.second;
            if (kv.first == today) ms += SessLiveExtraMs((int)i);
            byDate[kv.first].push_back({se.name, ms});
        }
        if (!se.days.count(today) && SessLiveExtraMs((int)i) > 0)
            byDate[today].push_back({se.name, SessLiveExtraMs((int)i)});
    }
    for (auto& kv : byDate) {
        auto& rows = kv.second;
        std::sort(rows.begin(), rows.end(),
                  [](const auto& a, const auto& b) {
                      return _wcsicmp(a.first.c_str(), b.first.c_str()) < 0;
                  });
        for (const auto& r : rows) {
            std::wstring main, centis;
            FormatParts(r.second, main, centis);
            out += kv.first + ";" + SessCsvField(r.first) + ";" +
                   SessWideToUtf8(main) + ";\n";
        }
    }
    out += "\n";
    for (size_t i = 0; i < g_sessions.size(); ++i) {
        const Session& se = g_sessions[i];
        std::wstring main, centis;
        FormatParts(SessDisplayTotalMs((int)i), main, centis);
        out += SessWideToUtf8(T(L"Total", L"Total")) + ";" +
               SessCsvField(se.name) + ";" +
               SessWideToUtf8(main) + ";" + std::to_string(se.starts) +
               "\n";
    }
    return out;
}
static RectF EditInputRect(float s) {
    RectF card = SessCardRect(400, 216, s);
    return RectF(card.X + 24 * s, card.Y + 58 * s,
                 card.Width - 48 * s, 46 * s);
}
static int EditSelStart() { return std::min(g_editAnchor, g_editCaret); }
static int EditSelEnd() { return std::max(g_editAnchor, g_editCaret); }
static void EditBlinkReset() {
    g_editBlink = true;
    if (g_hwnd) SetTimer(g_hwnd, 5, 530, nullptr);
}
static void EditSetCaret(int pos, bool extend) {
    g_editCaret = std::clamp(pos, 0, (int)g_editText.size());
    if (!extend) g_editAnchor = g_editCaret;
    EditBlinkReset();
    SessInvalidate();
}
static bool EditDeleteSelection() {
    if (g_editAnchor == g_editCaret) return false;
    int a = EditSelStart(), b = EditSelEnd();
    g_editText.erase(a, b - a);
    g_editCaret = g_editAnchor = a;
    return true;
}
static void EditInsert(const std::wstring& raw) {
    std::wstring clean;
    for (wchar_t c : raw)
        if (c >= 32 && c != 127) clean += c;
    if (clean.empty()) return;
    EditDeleteSelection();
    int room = 40 - (int)g_editText.size();
    if (room <= 0) return;
    clean = clean.substr(0, room);
    g_editText.insert(g_editCaret, clean);
    g_editCaret += (int)clean.size();
    g_editAnchor = g_editCaret;
    g_editError = false;
    EditBlinkReset();
    SessInvalidate();
}
static std::wstring EditClipboardText() {
    std::wstring out;
    if (!OpenClipboard(g_hwnd)) return out;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (h) {
        const wchar_t* s = (const wchar_t*)GlobalLock(h);
        if (s) {
            out = s;
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return out;
}
static void SessOpenEdit(int idx, int returnUi) {
    if (idx >= (int)g_sessions.size()) idx = -1;
    g_editIdx = idx;
    g_editText = idx >= 0 ? g_sessions[idx].name : L"";
    g_editCaret = g_editAnchor = (int)g_editText.size();
    g_editError = false;
    g_sessReturnUi = returnUi;
    g_sessUi = SESS_EDIT;
    EditBlinkReset();
    SessInvalidate();
}
static void SessConfirmEdit() {
    std::wstring name = g_editText;
    size_t a = name.find_first_not_of(L" \t");
    size_t b = name.find_last_not_of(L" \t");
    name = a == std::wstring::npos ? L"" : name.substr(a, b - a + 1);
    if (name.empty()) {
        g_editError = true;
        g_editErrorText = T(L"Give the session a name.",
                            L"Dê um nome para a sessão.");
        SessInvalidate();
        return;
    }
    int dup = SessFind(name);
    if (dup >= 0 && dup != g_editIdx) {
        g_editError = true;
        g_editErrorText = T(L"A session with this name already exists.",
                            L"Já existe uma sessão com esse nome.");
        SessInvalidate();
        return;
    }
    if (g_editIdx >= 0 && g_editIdx < (int)g_sessions.size()) {
        g_sessions[g_editIdx].name = name;
        SaveState();
        g_sessUi = g_sessReturnUi;
    } else {
        Session se; se.name = name;
        g_sessions.push_back(se);
        int newIdx = (int)g_sessions.size() - 1;
        g_sessUi = SESS_NONE;
        SelectSession(newIdx);
    }
    SessInvalidate();
}
static void SessConfirmDelete() {
    if (g_deleteIdx < 0 || g_deleteIdx >= (int)g_sessions.size()) {
        g_sessUi = SESS_NONE;
        SessInvalidate();
        return;
    }
    SessSync();
    bool wasActive = g_deleteIdx == g_activeSession;
    g_sessions.erase(g_sessions.begin() + g_deleteIdx);
    if (wasActive) g_activeSession = -1;
    else if (g_deleteIdx < g_activeSession) --g_activeSession;
    g_sessLastMs = EpochMs();
    g_sessCounting = SessIsCounting();
    g_sessUi = SESS_NONE;
    SaveState();
    SessInvalidate();
}
static void SessHandleClick(int kind, int idx) {
    switch (g_sessUi) {
        case SESS_DROPDOWN:
            if (kind == 1) g_sessUi = SESS_NONE;
            else if (kind == 2) { g_sessUi = SESS_NONE; SelectSession(idx); }
            else if (kind == 3) SessOpenEdit(idx, SESS_DROPDOWN);
            else if (kind == 4) { g_deleteIdx = idx; g_sessUi = SESS_DELETE; }
            else if (kind == 5) SessOpenEdit(-1, SESS_DROPDOWN);
            else if (kind == 13) { g_rankScroll = 0; g_rankingExportOpen = false; g_chartPeriodOpen = false; SessChartTipClear(); g_sessUi = SESS_RANKING; }
            else if (kind == 8) { g_sessReturnUi = SESS_DROPDOWN; g_sessUi = SESS_INFO; g_infoScroll = 0; }
            else g_sessUi = SESS_NONE;
            break;
        case SESS_EDIT:
            if (kind == 6) SessConfirmEdit();
            else if (kind == 10) g_sessUi = g_sessReturnUi;
            break;
        case SESS_DELETE:
            if (kind == 11) SessConfirmDelete();
            else if (kind == 10) g_sessUi = SESS_DROPDOWN;
            break;
        case SESS_INFO:
            if (kind == 12) g_sessUi = g_sessReturnUi;
            break;
        case SESS_RANKING:
            if (kind == 15) {
                g_rankingExportOpen = false;
                SessChartTipClear();
                ExportSessionsCsv();
            } else if (kind == 17) {
                g_chartPeriod = idx;
                g_chartPeriodOpen = false;
                SessChartTipClear();
                SaveState();
            } else if (kind == 14) {
                g_rankingExportOpen = !g_rankingExportOpen;
                g_chartPeriodOpen = false;
                SessChartTipClear();
            } else if (kind == 16) {
                g_chartPeriodOpen = !g_chartPeriodOpen;
                g_rankingExportOpen = false;
                SessChartTipClear();
            } else if (g_rankingExportOpen || g_chartPeriodOpen) {

                g_rankingExportOpen = false;
                g_chartPeriodOpen = false;
            } else if (kind == 12) { g_sessUi = SESS_NONE; g_rankingExportOpen = false; g_chartPeriodOpen = false; SessChartTipClear(); }
            break;
        default: break;
    }
    SessInvalidate();
}

static std::wstring StateDir() {
    wchar_t path[MAX_PATH] = {0};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, path))) {
        std::wstring dir = std::wstring(path) + L"\\StudyTimer";
        CreateDirectoryW(dir.c_str(), nullptr);
        return dir;
    }
    return L".";
}

static std::wstring AlarmCustomExt(const std::wstring& name) {
    size_t dot = name.find_last_of(L'.');
    if (dot == std::wstring::npos || dot + 1 >= name.size()) return L"";
    std::wstring ext = name.substr(dot + 1);
    for (wchar_t& c : ext)
        if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a');
    if (ext == L"wav" || ext == L"mp3" || ext == L"ogg" ||
        ext == L"wma" || ext == L"m4a")
        return ext;
    return L"";
}
static std::wstring AlarmCustomPath() {
    std::wstring ext = AlarmCustomExt(g_alarmCustomFile);
    if (ext.empty()) return L"";
    wchar_t path[MAX_PATH] = {0};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, path)))
        return L"";
    return std::wstring(path) + L"\\StudyTimer\\custom-alarm." + ext;
}
static bool AlarmCustomExists() {
    std::wstring path = AlarmCustomPath();
    if (path.empty()) return false;
    DWORD attrs = GetFileAttributesW(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES &&
           !(attrs & FILE_ATTRIBUTE_DIRECTORY);
}
static bool SoundNoteVisible() {
    return g_alarmSound == 4 &&
           (!AlarmCustomExists() || g_alarmCustomInvalid.load());
}
static void SaveState() {
    SessSync();
    g_lastSaveMs = EpochMs();
    std::wstring dir = StateDir();
    std::wstring tmp = dir + L"\\estado.tmp";
    std::wstring dst = dir + L"\\estado.txt";
    std::wofstream f(tmp.c_str(), std::ios::trunc);
    if (!f) return;
    RECT rc = {0, 0, 0, 0};
    if (g_mini) {
        rc = g_preMiniNormalRect;
        if (g_hwnd) {
            RECT mr = {0, 0, 0, 0};
            if (GetWindowRect(g_hwnd, &mr)) {
                g_miniSavedX = mr.left;
                g_miniSavedY = mr.top;
                g_hasMiniPos = true;
            }
        }
    } else if (g_fullscreen) rc = g_preFullNormalRect;
    else if (g_hwnd) {

        WINDOWPLACEMENT wp = {};
        wp.length = sizeof(wp);
        if (GetWindowPlacement(g_hwnd, &wp)) rc = wp.rcNormalPosition;
        else GetWindowRect(g_hwnd, &rc);
    }
    f << L"dark=" << (g_dark ? 1 : 0) << L"\n";
    f << L"lang=" << kLangStateValues[LangIdx()] << L"\n";
    f << L"top=0\n";
    f << L"running=" << (g_running ? 1 : 0) << L"\n";
    f << L"elapsed=" << ElapsedMs() << L"\n";
    f << L"savedAt=" << EpochMs() << L"\n";
    f << L"win=" << rc.left << L"," << rc.top << L"," << rc.right << L"," << rc.bottom << L"\n";
    if (g_hasMiniPos)
        f << L"miniX=" << g_miniSavedX << L"\nminiY=" << g_miniSavedY << L"\n";
    f << L"mode=" << g_mode << L"\n";
    f << L"timerDuration=" << g_timerDurationMs << L"\n";
    f << L"timerRemaining=" << TimerRemainingMs() << L"\n";
    f << L"timerRunning=" << (g_timerRunning ? 1 : 0) << L"\n";
    f << L"timerFinished=" << (g_timerFinished ? 1 : 0) << L"\n";
    f << L"alarmOn=" << (g_alarmOn ? 1 : 0) << L"\n";
    f << L"alarmSound=" << g_alarmSound << L"\n";
    f << L"alarmCustomFile=" << SessEncode(g_alarmCustomFile) << L"\n";
    f << L"pomoFocus=" << g_pomoFocusMin << L"\n";
    f << L"pomoBreak=" << g_pomoBreakMin << L"\n";
    f << L"pomoPhase=" << g_pomoPhase << L"\n";
    f << L"pomoCycle=" << g_pomoCycle << L"\n";
    f << L"pomoRemaining=" << PomoRemainingMs() << L"\n";
    f << L"pomoRunning=" << (g_pomoRunning ? 1 : 0) << L"\n";
    f << L"sessionAsk=" << (g_sessionAsk ? 1 : 0) << L"\n";
    f << L"chartPeriod=" << g_chartPeriod << L"\n";
    f << L"sessionActive="
      << (g_activeSession >= 0 &&
                  g_activeSession < (int)g_sessions.size()
              ? SessEncode(g_sessions[g_activeSession].name)
                               : std::wstring())
      << L"\n";
    for (const Session& se : g_sessions) {
        f << L"session=" << SessEncode(se.name) << L"|" << se.totalMs
          << L"|" << se.starts << L"|";
        bool first = true;
        for (const auto& kv : se.days) {
            if (!first) f << L",";
            first = false;
            f << SessUtf8ToWide(kv.first) << L":" << kv.second;
        }
        f << L"\n";
    }
    f << L"laps=";
    for (size_t i = 0; i < g_laps.size(); ++i) {
        if (i) f << L",";
        f << g_laps[i];
    }
    f << L"\n";

    f << L"lapSessions=";
    for (size_t i = 0; i < g_laps.size(); ++i) {
        if (i) f << L",";
        if (i < g_lapSessions.size()) {
            const std::wstring& v = g_lapSessions[i];
            f << (v == L"*" ? v : SessEncode(v));
        }
    }
    f << L"\n";
    f.close();

    MoveFileExW(tmp.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
static bool SystemPrefersDark() {
    DWORD value = 0, size = sizeof(value);
    if (RegGetValueW(HKEY_CURRENT_USER,
                     L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &value, &size) == ERROR_SUCCESS) {
        return value == 0;
    }
    return true;
}
static void LoadState() {
    g_dark = SystemPrefersDark();
    g_lang = DetectSystemLang();
    std::wstring path = StateDir() + L"\\estado.txt";
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {

        wchar_t appdata[MAX_PATH] = {0};
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, appdata))) {
            std::wstring old = std::wstring(appdata) + L"\\Cronometro\\estado.txt";
            if (GetFileAttributesW(old.c_str()) != INVALID_FILE_ATTRIBUTES)
                CopyFileW(old.c_str(), path.c_str(), TRUE);
        }
    }
    std::wifstream f(path.c_str());
    if (!f) { g_sessLastMs = EpochMs(); return; }
    std::wstring line;
    long long elapsed = 0, savedAt = 0;
    bool wasRunning = false;
    bool timerWasRunning = false;
    bool pomoWasRunning = false;
    bool gotMiniX = false, gotMiniY = false;
    std::wstring activeName;
    while (std::getline(f, line)) {
        size_t eq = line.find(L'=');
        if (eq == std::wstring::npos) continue;
        std::wstring key = line.substr(0, eq);
        std::wstring val = line.substr(eq + 1);
        try {
            if (key == L"dark") g_dark = std::stoi(val) != 0;
            else if (key == L"lang") g_lang = ParseLangValue(val, g_lang);
            else if (key == L"top") {   }
            else if (key == L"miniX") { g_miniSavedX = std::stoi(val); gotMiniX = true; }
            else if (key == L"miniY") { g_miniSavedY = std::stoi(val); gotMiniY = true; }
            else if (key == L"running") wasRunning = std::stoi(val) != 0;
            else if (key == L"elapsed") elapsed = std::stoll(val);
            else if (key == L"savedAt") savedAt = std::stoll(val);
            else if (key == L"mode")
                g_mode = std::stoi(val) == 1 ? MODE_TIMER
                         : std::stoi(val) == 2 ? MODE_POMODORO : MODE_STOPWATCH;
            else if (key == L"pomoFocus") g_pomoFocusMin = std::max(1, std::min(99, std::stoi(val)));
            else if (key == L"pomoBreak") g_pomoBreakMin = std::max(1, std::min(99, std::stoi(val)));
            else if (key == L"pomoPhase") g_pomoPhase = std::max(0, std::min(2, std::stoi(val)));
            else if (key == L"pomoCycle") g_pomoCycle = std::max(1, std::min(4, std::stoi(val)));
            else if (key == L"pomoRemaining") g_pomoRemainingMs = std::stoll(val);
            else if (key == L"pomoRunning") pomoWasRunning = std::stoi(val) != 0;
            else if (key == L"timerDuration") g_timerDurationMs = std::stoll(val);
            else if (key == L"timerRemaining") g_timerRemainingMs = std::stoll(val);
            else if (key == L"timerRunning") timerWasRunning = std::stoi(val) != 0;
            else if (key == L"timerFinished") g_timerFinished = std::stoi(val) != 0;
            else if (key == L"alarmOn") g_alarmOn = std::stoi(val) != 0;
            else if (key == L"alarmSound")
                g_alarmSound = std::max(0, std::min(4, std::stoi(val)));
            else if (key == L"alarmCustomFile")
                g_alarmCustomFile = SessDecode(val);
            else if (key == L"sessionAsk") g_sessionAsk = std::stoi(val) != 0;
            else if (key == L"chartPeriod")
                g_chartPeriod = std::max(0, std::min(3, std::stoi(val)));
            else if (key == L"sessionActive") activeName = SessDecode(val);
            else if (key == L"session") {
                std::vector<std::wstring> parts;
                std::wstringstream ss(val);
                std::wstring part;
                while (std::getline(ss, part, L'|')) parts.push_back(part);
                if (parts.size() >= 2) {
                    Session se;
                    se.name = SessDecode(parts[0]);
                    se.totalMs = std::stoll(parts[1]);

                    size_t daysIdx = 2;
                    if (parts.size() >= 3 && !parts[2].empty() &&
                        parts[2].find(L':') == std::wstring::npos) {
                        se.starts = std::stoll(parts[2]);
                        daysIdx = 3;
                    }
                    if (parts.size() > daysIdx && !parts[daysIdx].empty()) {
                        std::wstringstream ds(parts[daysIdx]);
                        std::wstring d;
                        while (std::getline(ds, d, L',')) {
                            size_t colon = d.find(L':');
                            if (colon != std::wstring::npos)
                                se.days[SessWideToUtf8(d.substr(0, colon))] =
                                    std::stoll(d.substr(colon + 1));
                        }
                    }
                    if (!se.name.empty()) g_sessions.push_back(se);
                }
            }
            else if (key == L"laps" && !val.empty()) {
                std::wstringstream ss(val);
                std::wstring item;
                while (std::getline(ss, item, L',')) {
                    if (!item.empty()) g_laps.push_back(std::stoll(item));
                }
            }
            else if (key == L"lapSessions") {
                g_lapSessions.clear();
                std::wstringstream ss(val);
                std::wstring item;

                while (std::getline(ss, item, L','))
                    g_lapSessions.push_back(
                        item == L"*" ? item : SessDecode(item));
                if (!val.empty() && val.back() == L',')
                    g_lapSessions.push_back(L"");
            } else if (key == L"win") {
                std::wstringstream ss(val);
                std::wstring item;
                long v[4] = {0, 0, 0, 0};
                int i = 0;
                while (i < 4 && std::getline(ss, item, L',')) v[i++] = std::stol(item);
                if (i == 4 && v[2] > v[0] && v[3] > v[1]) {
                    g_savedRect = {v[0], v[1], v[2], v[3]};
                    g_hasSavedRect = true;
                }
            }
        } catch (...) {   }
    }
    g_hasMiniPos = gotMiniX && gotMiniY;
    g_activeSession = activeName.empty() ? -1 : SessFind(activeName);

    long long timerRemainSave = g_timerRemainingMs;
    int pomoPhaseSave = g_pomoPhase, pomoCycleSave = g_pomoCycle;
    long long pomoRemainSave = g_pomoRemainingMs;
    if (wasRunning && savedAt > 0) {

        long long extra = EpochMs() - savedAt;
        if (extra > 0) elapsed += extra;
        g_running = true;
        g_steadyStart = Clock::now();
    }
    g_accumMs = elapsed < 0 ? 0 : elapsed;
    if (g_timerDurationMs < 0) g_timerDurationMs = 0;
    if (timerWasRunning && savedAt > 0) {
        long long extra = EpochMs() - savedAt;
        if (extra > 0) g_timerRemainingMs -= extra;
        if (g_timerRemainingMs <= 0) {
            g_timerRemainingMs = 0;
            g_timerFinished = true;
            TimerExpiredWhileClosed = true;
            g_mode = MODE_TIMER;
        } else {
            g_timerRunning = true;
            g_timerSteadyStart = Clock::now();
        }
    }
    if (g_timerRemainingMs < 0) g_timerRemainingMs = 0;
    g_pomoRemainingMs = std::max(0LL, std::min(g_pomoRemainingMs,
                                               PomoPhaseDurationMs()));
    if (pomoWasRunning && savedAt > 0) {
        long long extra = std::max(0LL, EpochMs() - savedAt);
        g_pomoRunning = true;

        for (int guard = 0; guard < 10000 && extra >= g_pomoRemainingMs; ++guard) {
            extra -= g_pomoRemainingMs;
            PomoAdvancePhase();
            if (extra == 0) {
                g_pomoRunning = false;
                break;
            }
        }
        if (g_pomoRunning) {
            g_pomoRemainingMs -= extra;
            g_pomoSteadyStart = Clock::now();
        }
    }

    if (savedAt > 0 && g_activeSession >= 0) {
        long long extra = EpochMs() - savedAt;
        if (extra > 0) {
            std::vector<std::pair<long long, long long>> iv;
            if (wasRunning) iv.push_back({0, extra});
            if (timerWasRunning)
                iv.push_back({0, std::min(extra, timerRemainSave)});
            if (pomoWasRunning) {
                int phase = pomoPhaseSave, cycle = pomoCycleSave;
                long long remain = pomoRemainSave, t = 0;
                auto durOf = [&](int ph) {
                    int mins = ph == PHASE_FOCUS ? g_pomoFocusMin
                               : ph == PHASE_BREAK ? g_pomoBreakMin : 15;
                    return (long long)mins * 60 * 1000;
                };
                for (int guard = 0; guard < 10000 && t < extra; ++guard) {
                    long long seg = std::min(remain, extra - t);
                    if (phase == PHASE_FOCUS && seg > 0)
                        iv.push_back({t, t + seg});
                    t += seg;
                    if (seg < remain) break;
                    if (phase == PHASE_FOCUS)
                        phase = cycle >= 4 ? PHASE_LONG_BREAK : PHASE_BREAK;
                    else if (phase == PHASE_BREAK) {
                        cycle = std::min(4, cycle + 1);
                        phase = PHASE_FOCUS;
                    } else {
                        cycle = 1;
                        phase = PHASE_FOCUS;
                    }
                    remain = durOf(phase);
                }
            }
            std::sort(iv.begin(), iv.end());
            long long curA = -1, curB = -1;
            for (auto& seg : iv) {
                if (curA < 0) { curA = seg.first; curB = seg.second; }
                else if (seg.first <= curB) curB = std::max(curB, seg.second);
                else {
                    SessCreditInterval(savedAt + curA, savedAt + curB,
                                       g_activeSession);
                    curA = seg.first; curB = seg.second;
                }
            }
            if (curA >= 0)
                SessCreditInterval(savedAt + curA, savedAt + curB,
                                   g_activeSession);
        }
    }
    g_sessLastMs = EpochMs();
    g_sessCounting = SessIsCounting();
}

struct Layout {
    float w, h, pad, titleH;
    RectF sessionPill, sessionInfoBtn, rankingBtn;
    RectF themeBtn, maxBtn, minBtn, closeBtn, miniBtn;
    RectF miniPlayBtn, miniExitBtn, miniCloseBtn;
    RectF githubLink;
    RectF modeSeg, modeSwBtn, modeTimerBtn, modePomoBtn;
    RectF fieldRect[3];
    RectF pomoFieldRect[2];
    RectF pomoInfoLink, pomoInfoCard, pomoInfoCloseBtn;
    RectF helpBtn, helpCard, helpCloseBtn, langBtn;
    RectF ring;
    RectF lapBtn, resetBtn, mainBtn, restartBtn, skipBtn;
    RectF chipLink[2];
    RectF lapsCard, clearLapsBtn;
    RectF soundCard, soundCloseBtn, soundAlarmBtn;
    RectF soundRow[5], soundPlay[5], soundChooseBtn;
};
static RectF SessInfoCardRect(float s);
static RectF PomoInfoCardRect(float s);
static Layout ComputeLayout(float w, float h) {
    float s = g_scale;
    g_layoutW = w; g_layoutH = h;
    Layout L;
    L.w = w; L.h = h; L.pad = 24 * s; L.titleH = 48 * s;
    float btnY = 10 * s, btnH = 28 * s;

    L.closeBtn = RectF(w - 12 * s - 32 * s, btnY, 32 * s, btnH);
    L.maxBtn = RectF(L.closeBtn.X - 4 * s - 32 * s, btnY, 32 * s, btnH);
    L.minBtn = RectF(L.maxBtn.X - 4 * s - 32 * s, btnY, 32 * s, btnH);
    L.miniBtn = RectF(L.minBtn.X - 4 * s - 32 * s, btnY, 32 * s, btnH);
    L.themeBtn = RectF(L.miniBtn.X - 8 * s - 44 * s, btnY, 44 * s, btnH);
    L.miniCloseBtn = RectF(8 * s, 8 * s, 32 * s, 28 * s);
    L.miniExitBtn = RectF(w - 8 * s - 32 * s, 8 * s, 32 * s, 28 * s);
    L.miniPlayBtn = RectF((w - 40 * s) / 2.0f, h - 12 * s - 40 * s,
                          40 * s, 40 * s);
    L.helpBtn = RectF(L.themeBtn.X - 4 * s - 54 * s, btnY, 54 * s, btnH);

    L.langBtn = RectF(L.helpBtn.X - 4 * s - 56 * s, btnY, 56 * s, btnH);

    float extraY = std::max(0.0f, (h - 700 * s) / 2.0f);

    float rankW = 38 * s, infoW = 32 * s, rankGap = 8 * s;

    float estW = (118.0f +
                  6.4f * (float)wcslen(T(L"Study session:", L"Sessão de estudo:")) +
                  7.6f * (float)ActiveSessionName().size()) * s;
    float pillMax = std::max(200 * s,
                             std::min(420 * s, w - 48 * s - infoW - rankW -
                                                   rankGap * 2));
    float pillW = std::clamp(estW, std::min(250 * s, pillMax), pillMax);
    float groupX = (w - (pillW + rankGap + infoW + rankGap + rankW)) / 2.0f;
    L.sessionPill = RectF(groupX, L.titleH + 5 * s + extraY, pillW, 32 * s);
    L.sessionInfoBtn = RectF(groupX + pillW + rankGap, L.sessionPill.Y,
                             infoW, 32 * s);
    L.rankingBtn = RectF(L.sessionInfoBtn.GetRight() + rankGap,
                         L.sessionPill.Y, rankW, 32 * s);
    float segW = std::min(392 * s, w - 48 * s), segH = 36 * s;
    L.modeSeg = RectF((w - segW) / 2.0f, L.titleH + 44 * s + extraY, segW, segH);
    float segBtnW = (segW - 8 * s) / 3;
    L.modeSwBtn = RectF(L.modeSeg.X + 3 * s, L.modeSeg.Y + 3 * s,
                        segBtnW, segH - 6 * s);
    L.modeTimerBtn = RectF(L.modeSwBtn.GetRight() + 1 * s, L.modeSeg.Y + 3 * s,
                           segBtnW, segH - 6 * s);
    L.modePomoBtn = RectF(L.modeTimerBtn.GetRight() + 1 * s, L.modeSeg.Y + 3 * s,
                          segBtnW, segH - 6 * s);

    float ringD = std::min(w - 120 * s, 248 * s);
    ringD = std::max(ringD, 190 * s);
    float ringTop = L.titleH + 92 * s + extraY;
    L.ring = RectF((w - ringD) / 2.0f, ringTop, ringD, ringD);

    float btnsY = ringTop + ringD + 18 * s;
    float bh = 44 * s;
    if (g_mode == MODE_POMODORO) {
        float mainW = 128 * s, sideW = 78 * s, gap = 8 * s;
        float x = (w - (sideW * 3 + mainW + gap * 3)) / 2.0f;
        L.lapBtn = RectF(x, btnsY, sideW, bh);
        L.mainBtn = RectF(x + sideW + gap, btnsY, mainW, bh);
        L.restartBtn = RectF(L.mainBtn.GetRight() + gap, btnsY, sideW, bh);
        L.skipBtn = RectF(L.restartBtn.GetRight() + gap, btnsY, sideW, bh);
        L.resetBtn = RectF(0, 0, 0, 0);
    } else if (g_mode == MODE_STOPWATCH) {

        float markW = 78 * s, resetW = 78 * s, mainW = 132 * s,
              restartW = 92 * s, gap = 8 * s;
        float totalW = markW + resetW + mainW + restartW + gap * 3;
        float x = (w - totalW) / 2.0f;
        L.lapBtn = RectF(x, btnsY, markW, bh);
        L.resetBtn = RectF(L.lapBtn.GetRight() + gap, btnsY, resetW, bh);
        L.mainBtn = RectF(L.resetBtn.GetRight() + gap, btnsY, mainW, bh);
        L.restartBtn = RectF(L.mainBtn.GetRight() + gap, btnsY, restartW, bh);
        L.skipBtn = RectF(0, 0, 0, 0);
    } else {
        float mainW = 142 * s, sideW = 98 * s, gap = 10 * s;
        float totalW = sideW * 2 + mainW + gap * 2;
        float x = (w - totalW) / 2.0f;
        L.lapBtn = RectF(x, btnsY, sideW, bh);
        L.mainBtn = RectF(x + sideW + gap, btnsY, mainW, bh);
        L.restartBtn = RectF(x + sideW + gap + mainW + gap, btnsY, sideW, bh);
        L.skipBtn = RectF(0, 0, 0, 0);
        L.resetBtn = RectF(0, 0, 0, 0);
    }

    float linksY = btnsY + bh + 8 * s, linkH = 28 * s, linkGap = 8 * s;
    if (g_mode == MODE_STOPWATCH) {
        L.chipLink[0] = L.chipLink[1] = RectF(0, 0, 0, 0);
    } else {
        float linkW[2] = {108, 92};
        float linksTotal = (linkW[0] + linkW[1]) * s + linkGap;
        float lx = (w - linksTotal) / 2.0f;
        L.chipLink[0] = RectF(lx, linksY, linkW[0] * s, linkH);
        L.chipLink[1] = RectF(L.chipLink[0].GetRight() + linkGap, linksY,
                              linkW[1] * s, linkH);
    }

    float cardTop = g_mode == MODE_STOPWATCH ? btnsY + bh + 10 * s
                                             : linksY + linkH + 10 * s;
    float cardBottom = h - 48 * s;
    float cardW = std::min(w - L.pad * 2, 612 * s);
    L.lapsCard = RectF((w - cardW) / 2.0f, cardTop, cardW,
                       std::max(cardBottom - cardTop, 60 * s));

    L.clearLapsBtn = RectF(L.lapsCard.GetRight() - 48 * s, cardTop + 6 * s,
                           32 * s, 28 * s);
    L.githubLink = RectF(w - L.pad - 112 * s, h - 34 * s, 112 * s, 24 * s);
    {
        float fieldW = 76 * s, fieldH = 54 * s, colonW = 18 * s;
        float totalW = fieldW * 3 + colonW * 2;
        float fx = (w - totalW) / 2.0f;
        float fy = L.lapsCard.Y + (L.lapsCard.Height - fieldH - 24 * s) / 2.0f;
        for (int i = 0; i < 3; ++i) {
            L.fieldRect[i] = RectF(fx + i * (fieldW + colonW), fy, fieldW, fieldH);
        }
        float pfx = (w - (fieldW * 2 + 28 * s)) / 2.0f;
        for (int i = 0; i < 2; ++i) {
            L.pomoFieldRect[i] = RectF(pfx + i * (fieldW + 28 * s), fy - 14 * s,
                                       fieldW, fieldH);
        }

        L.pomoInfoLink = RectF((w - 30 * s) / 2.0f,
                               L.pomoFieldRect[0].GetBottom() + 32 * s,
                               30 * s, 30 * s);
        L.pomoInfoCard = PomoInfoCardRect(s);
        {
            float hs = std::min(s, g_baseScale * 1.25f);
            L.pomoInfoCloseBtn = RectF(L.pomoInfoCard.GetRight() - 52 * hs,
                                       L.pomoInfoCard.Y + 18 * hs,
                                       34 * hs, 30 * hs);
        }

        float hs = std::min(s, g_baseScale * 1.25f);
        float helpW = std::min(880 * hs, w * 0.90f);
        float helpH = std::min(680 * hs, h * 0.92f);
        L.helpCard = RectF((w - helpW) / 2.0f, (h - helpH) / 2.0f, helpW, helpH);
        L.helpCloseBtn = RectF(L.helpCard.GetRight() - 44 * s, L.helpCard.Y + 10 * s,
                               34 * s, 30 * s);

        float ms = SessModalScale(s);
        float soundH = 372.0f + (SoundNoteVisible() ? 24.0f : 0.0f);
        L.soundCard = SessCardRectScaled(380, soundH, ms, s);
        L.soundCloseBtn = RectF(L.soundCard.GetRight() - 46 * ms,
                                L.soundCard.Y + 10 * ms, 28 * ms, 28 * ms);
        float sx = L.soundCard.X + 18 * ms;
        float sw = L.soundCard.Width - 36 * ms;
        L.soundAlarmBtn = RectF(sx, L.soundCard.Y + 48 * ms, sw, 42 * ms);
        float rowY = L.soundCard.Y + 100 * ms;
        for (int i = 0; i < 5; ++i) {
            float rowH = (i == 4 ? 56.0f : 44.0f) * ms;
            L.soundRow[i] = RectF(sx, rowY, sw, rowH);
            L.soundPlay[i] = RectF(sx + sw - 46 * ms,
                                   rowY + (rowH - 34 * ms) / 2,
                                   34 * ms, 34 * ms);
            rowY += rowH + 6 * ms;
        }
        L.soundChooseBtn = RectF(L.soundPlay[4].X - 84 * ms,
                                 L.soundPlay[4].Y, 76 * ms, 34 * ms);
    }
    return L;
}
static bool Inside(const RectF& r, float x, float y) {
    return x >= r.X && x <= r.GetRight() && y >= r.Y && y <= r.GetBottom();
}

static RectF LangMenuRect(const Layout& L, float s) {
    float mw = 184 * s, mh = (UI_LANG_COUNT * 32 + 8) * s;
    float x = std::min(std::max(L.langBtn.X, 8 * s),
                       std::max(8 * s, L.w - 8 * s - mw));
    float y = L.langBtn.GetBottom() + 6 * s;
    if (y + mh > L.h - 8 * s) y = std::max(8 * s, L.h - 8 * s - mh);
    return RectF(x, y, mw, mh);
}
static RectF LangMenuItemRect(const Layout& L, float s, int i) {
    RectF menu = LangMenuRect(L, s);
    return RectF(menu.X + 4 * s, menu.Y + 4 * s + i * 32 * s,
                 menu.Width - 8 * s, 32 * s);
}
static int LangMenuHit(const Layout& L, float s, float x, float y) {
    if (!g_langOpen) return -1;
    for (int i = 0; i < UI_LANG_COUNT; ++i)
        if (Inside(LangMenuItemRect(L, s, i), x, y)) return i;
    return -1;
}

static float MarkerHeaderH(float s) { return 40 * s; }
static float MarkerRowH(float s) { return 38 * s; }
static RectF MarkerCopyRect(const Layout& L, float rowY) {
    float s = g_scale;
    return RectF(L.lapsCard.GetRight() - 46 * s, rowY + 4 * s,
                 30 * s, 30 * s);
}
static int MarkerCopyHit(const Layout& L, float x, float y) {
    if (g_mode != MODE_STOPWATCH || g_laps.empty()) return -1;
    float s = g_scale;
    float rowsTop = L.lapsCard.Y + MarkerHeaderH(s);
    float rowsH = L.lapsCard.Height - MarkerHeaderH(s);
    float rowH = MarkerRowH(s);

    if (y < rowsTop || y > rowsTop + rowsH - 6 * s ||
        x < L.lapsCard.X + 1 || x > L.lapsCard.GetRight() - 1)
        return -1;
    float contentH = rowH * (float)g_laps.size();
    float maxScroll = std::max(0.0f, contentH - rowsH);
    float scroll = std::max(0.0f, std::min(g_scrollPx, maxScroll));
    for (int display = 0; display < (int)g_laps.size(); ++display) {
        int i = (int)g_laps.size() - 1 - display;
        float rowY = rowsTop + display * rowH - scroll;
        if (rowY + rowH < rowsTop || rowY > rowsTop + rowsH) continue;
        if (Inside(MarkerCopyRect(L, rowY), x, y)) return i;
    }
    return -1;
}
static int HitButton(const Layout& L, float x, float y) {
    if (g_mini) {
        if (Inside(L.miniCloseBtn, x, y)) return BTN_MINI_CLOSE;
        if (Inside(L.miniExitBtn, x, y)) return BTN_MINI_EXIT;
        if (Inside(L.miniPlayBtn, x, y)) return BTN_MINI_PLAY;
        return BTN_NONE;
    }
    if (g_sessUi != SESS_NONE) {

        if (Inside(L.closeBtn, x, y)) return BTN_CLOSE;
        if (Inside(L.maxBtn, x, y)) return BTN_MAX;
        if (Inside(L.minBtn, x, y)) return BTN_MIN;
        return BTN_NONE;
    }
    if (g_helpOpen) {
        if (Inside(L.helpCloseBtn, x, y)) return BTN_HELP_CLOSE;
        if (Inside(L.helpBtn, x, y)) return BTN_HELP;
        return BTN_NONE;
    }
    if (g_pomoInfoOpen) {
        if (Inside(L.pomoInfoCloseBtn, x, y)) return BTN_POMO_INFO_CLOSE;
        return BTN_NONE;
    }
    if (g_soundOpen) {
        if (Inside(L.soundCloseBtn, x, y)) return BTN_SOUND_CLOSE;
        if (Inside(L.soundAlarmBtn, x, y)) return BTN_ALARM_TOGGLE;
        for (int i = 0; i < 5; ++i)
            if (Inside(L.soundPlay[i], x, y)) return BTN_SOUND_PLAY0 + i;
        if (Inside(L.soundChooseBtn, x, y)) return BTN_SOUND_CHOOSE;
        for (int i = 0; i < 5; ++i)
            if (Inside(L.soundRow[i], x, y)) return BTN_SOUND_ROW0 + i;
        return BTN_NONE;
    }
    if (g_langOpen) {
        int item = LangMenuHit(L, g_scale, x, y);
        if (item >= 0) return BTN_LANG_ITEM0 + item;
        if (Inside(L.langBtn, x, y)) return BTN_LANG;
        if (Inside(L.closeBtn, x, y)) return BTN_CLOSE;
        if (Inside(L.maxBtn, x, y)) return BTN_MAX;
        if (Inside(L.minBtn, x, y)) return BTN_MIN;
        return BTN_NONE;
    }
    if (Inside(L.closeBtn, x, y)) return BTN_CLOSE;
    if (Inside(L.helpBtn, x, y)) return BTN_HELP;
    if (Inside(L.langBtn, x, y)) return BTN_LANG;
    if (Inside(L.minBtn, x, y)) return BTN_MIN;
    if (Inside(L.maxBtn, x, y)) return BTN_MAX;
    if (Inside(L.themeBtn, x, y)) return BTN_THEME;
    if (Inside(L.miniBtn, x, y)) return BTN_MINI;
    if (Inside(L.sessionPill, x, y)) return BTN_SESSION_PILL;
    if (Inside(L.sessionInfoBtn, x, y)) return BTN_SESSION_INFO;
    if (Inside(L.rankingBtn, x, y)) return BTN_RANKING;
    if (Inside(L.modeSwBtn, x, y)) return BTN_MODE_SW;
    if (Inside(L.modeTimerBtn, x, y)) return BTN_MODE_TIMER;
    if (Inside(L.modePomoBtn, x, y)) return BTN_MODE_POMO;
    if (Inside(L.mainBtn, x, y)) return BTN_MAIN;
    if (g_mode == MODE_STOPWATCH && Inside(L.resetBtn, x, y)) return BTN_RESET;
    if (Inside(L.lapBtn, x, y)) return g_mode == MODE_STOPWATCH ? BTN_LAP : BTN_RESET;
    if (Inside(L.restartBtn, x, y)) return BTN_RESTART;
    if (g_mode == MODE_POMODORO) {
        if (Inside(L.skipBtn, x, y)) return BTN_SKIP;
        for (int i = 0; i < 2; ++i)
            if (Inside(L.pomoFieldRect[i], x, y)) return BTN_POMO_FIELD_FOCUS + i;
        if (Inside(L.chipLink[0], x, y)) return BTN_ALARM_TOGGLE;
        if (Inside(L.chipLink[1], x, y)) return BTN_SOUND;
        if (Inside(L.pomoInfoLink, x, y)) return BTN_POMO_INFO;
    } else if (g_mode == MODE_TIMER) {
        for (int i = 0; i < 3; ++i)
            if (Inside(L.fieldRect[i], x, y)) return BTN_FIELD_H + i;
        if (Inside(L.chipLink[0], x, y)) return BTN_ALARM_TOGGLE;
        if (Inside(L.chipLink[1], x, y)) return BTN_SOUND;
    } else {
        if (Inside(L.clearLapsBtn, x, y)) return BTN_CLEAR_LAPS;
        if (MarkerCopyHit(L, x, y) >= 0) return BTN_MARKER_COPY;
    }
    if (Inside(L.githubLink, x, y)) return BTN_GITHUB;
    return BTN_NONE;
}
static bool ButtonEnabled(int id) {
    switch (id) {
        case BTN_LAP: return ElapsedMs() > 0;
        case BTN_RESET:
            if (g_mode == MODE_POMODORO)
                return g_pomoRunning || g_pomoPhase != PHASE_FOCUS ||
                       g_pomoCycle != 1 ||
                       PomoRemainingMs() != PomoPhaseDurationMs();
            if (g_mode == MODE_TIMER)
                return g_alarmRinging || g_timerFinished ||
                       TimerRemainingMs() != g_timerDurationMs;

            return ElapsedMs() >= 10;
        case BTN_CLEAR_LAPS: return !g_laps.empty();
        case BTN_MARKER_COPY: return true;
        case BTN_FIELD_H: case BTN_FIELD_M: case BTN_FIELD_S:
            return !g_timerRunning && !g_alarmRinging;
        case BTN_POMO_FIELD_FOCUS: case BTN_POMO_FIELD_BREAK:
            return !g_pomoRunning;
        case BTN_MAIN:
        case BTN_MINI_PLAY:
            return g_mode == MODE_TIMER
                       ? (g_alarmRinging || g_timerDurationMs > 0)
                       : true;
        default: return true;
    }
}

static void RoundRectPath(GraphicsPath& path, const RectF& r, float radius) {
    float d = radius * 2;
    path.Reset();
    path.AddArc(r.X, r.Y, d, d, 180, 90);
    path.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
    path.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90);
    path.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
    path.CloseFigure();
}
static void FillRound(Graphics& g, const RectF& r, float radius, const Color& c) {
    GraphicsPath path;
    RoundRectPath(path, r, radius);
    SolidBrush brush(c);
    g.FillPath(&brush, &path);
}
static void StrokeRound(Graphics& g, const RectF& r, float radius, const Color& c, float width = 1.0f) {
    GraphicsPath path;
    RoundRectPath(path, r, radius);
    Pen pen(c, width);
    g.DrawPath(&pen, &path);
}

static void LoadEmbeddedFonts() {
    HMODULE mod = GetModuleHandleW(nullptr);
    g_privateFonts = new PrivateFontCollection();
    for (int id = 201; id <= 204; ++id) {
        HRSRC res = FindResourceW(mod, MAKEINTRESOURCEW(id), RT_RCDATA);
        if (!res) continue;
        HGLOBAL data = LoadResource(mod, res);
        void* ptr = data ? LockResource(data) : nullptr;
        DWORD size = SizeofResource(mod, res);
        if (ptr && size) g_privateFonts->AddMemoryFont(ptr, (INT)size);
    }
    int count = g_privateFonts->GetFamilyCount();
    if (count > 0) {
        std::vector<FontFamily> fams((size_t)count);
        int found = 0;
        g_privateFonts->GetFamilies(count, fams.data(), &found);
        for (int i = 0; i < found; ++i) {
            WCHAR name[LF_FACESIZE] = {};
            if (fams[i].GetFamilyName(name) != Ok) continue;
            if (wcscmp(name, L"Poppins") == 0) g_famPoppins = fams[i].Clone();
            else if (wcscmp(name, L"Poppins SemiBold") == 0)
                g_famPoppinsSemi = fams[i].Clone();
            else if (wcscmp(name, L"Poppins Medium") == 0)
                g_famPoppinsMedium = fams[i].Clone();
            else if (wcscmp(name, L"Chakra Petch") == 0)
                g_famChakra = fams[i].Clone();
        }
    }
    g_poppinsLoaded = g_famPoppins && g_famPoppins->IsAvailable();
    g_chakraLoaded = g_famChakra && g_famChakra->IsAvailable();
}
static Font* MakeFont(float size, bool semibold, bool title = false,
                      bool medium = false, bool italic = false) {
    float px = size * g_scale;

    struct FontEntry { float px; bool semi; bool title; bool medium;
                       bool italic; Font* font; };
    static FontEntry cache[512];
    static int cacheCount = 0;
    float keyPx = floorf(px * 2.0f + 0.5f) / 2.0f;
    for (int i = 0; i < cacheCount; ++i)
        if (cache[i].px == keyPx && cache[i].semi == semibold &&
            cache[i].title == title && cache[i].medium == medium &&
            cache[i].italic == italic)
            return cache[i].font;
    bool cacheFull = cacheCount >= 512;
    Font* made = nullptr;
    auto finish = [&]() {
        if (!cacheFull)
            cache[cacheCount++] = {keyPx, semibold, title, medium, italic,
                                   made};
        return made;
    };
    px = keyPx;

    if (title && g_chakraLoaded) {
        made = new Font(g_famChakra, px, FontStyleBold, UnitPixel);
        return finish();
    }
    if (g_poppinsLoaded) {
        if (medium && g_famPoppinsMedium &&
            g_famPoppinsMedium->IsAvailable()) {
            made = new Font(g_famPoppinsMedium, px, FontStyleRegular,
                            UnitPixel);
            return finish();
        }
        if (semibold && g_famPoppinsSemi &&
            g_famPoppinsSemi->IsAvailable()) {
            made = new Font(g_famPoppinsSemi, px, FontStyleRegular,
                            UnitPixel);
            return finish();
        }
        made = new Font(g_famPoppins, px,
                        italic ? FontStyleItalic
                        : semibold ? FontStyleBold : FontStyleRegular,
                        UnitPixel);
        return finish();
    }
    if (semibold) {
        FontFamily fam(L"Segoe UI Semibold");
        if (fam.IsAvailable()) {
            made = new Font(&fam, px, FontStyleRegular, UnitPixel);
            return finish();
        }
        FontFamily base(L"Segoe UI");
        made = new Font(&base, px, FontStyleBold, UnitPixel); return finish();
    }
    FontFamily base(L"Segoe UI");
    made = new Font(&base, px,
                    italic ? FontStyleItalic : FontStyleRegular,
                    UnitPixel);
    return finish();
}
static void DrawTextIn(Graphics& g, const std::wstring& text, Font* font,
                       const Color& color, const RectF& rect,
                       StringAlignment horiz = StringAlignmentCenter,
                       StringAlignment vert = StringAlignmentCenter,
                       bool singleLine = false) {
    StringFormat fmt;
    fmt.SetAlignment(horiz);
    fmt.SetLineAlignment(vert);
    fmt.SetTrimming(StringTrimmingEllipsisCharacter);
    if (singleLine)
        fmt.SetFormatFlags(StringFormatFlagsNoWrap);
    SolidBrush brush(color);
    g.DrawString(text.c_str(), -1, font, rect, &fmt, &brush);
}
static SizeF Measure(Graphics& g, const std::wstring& text, Font* font) {
    RectF bounds;
    g.MeasureString(text.c_str(), -1, font, PointF(0, 0), &bounds);
    return SizeF(bounds.Width, bounds.Height);
}
static int EditPosAt(float x) {
    float s = g_scale;
    RectF input = EditInputRect(s);
    Graphics g(g_hwnd);
    Font* f = MakeFont(13.5f, false);
    float textX = input.X + 14 * s;
    float avail = input.Width - 28 * s;
    float caretW = Measure(g, g_editText.substr(0, g_editCaret), f).Width;
    float offset = caretW > avail - 4 * s ? caretW - avail + 4 * s : 0;
    float rel = x - textX + offset;
    int best = 0;
    float bestDist = 1e9f;
    for (int i = 0; i <= (int)g_editText.size(); ++i) {
        float w = Measure(g, g_editText.substr(0, i), f).Width;
        float d = fabsf(w - rel);
        if (d < bestDist) { bestDist = d; best = i; }
    }
    return best;
}
static float MeasureWrappedHeight(Graphics& g, const std::wstring& text,
                                  Font* font, float width) {
    RectF bounds;
    StringFormat fmt;
    fmt.SetAlignment(StringAlignmentNear);
    fmt.SetLineAlignment(StringAlignmentNear);
    g.MeasureString(text.c_str(), -1, font, RectF(0, 0, width, 1000), &fmt,
                    &bounds);
    return bounds.Height;
}

static std::vector<std::wstring> SessInfoBullets() {
    return {
        T(L"Sessions organize your study time by subject, like "
          L"Mathematics or Biology.",
          L"As sessões organizam seu tempo de estudo por matéria, "
          L"como Matemática ou Biologia."),
        T(L"With a session selected, all study time counts for it: "
          L"stopwatch, timer and Pomodoro focus.",
          L"Com uma sessão selecionada, todo o tempo de estudo "
          L"conta para ela: cronômetro, temporizador e foco do "
          L"Pomodoro."),
        T(L"In Free mode nothing is counted.",
          L"No modo Livre nada é contabilizado."),
        T(L"Switch sessions anytime in the pill above the modes.",
          L"Troque de sessão quando quiser no botão acima dos modos."),
        T(L"The trophy button next to the ? ranks sessions by "
          L"total time, with today's time and starts (each "
          L"Start / Resume press counts one).",
          L"O botão de troféu ao lado do ? mostra o ranking "
          L"por tempo total, com o tempo de hoje e os inícios "
          L"(cada Iniciar / Continuar conta um)."),
        T(L"Session time is not cleared when you reset the "
          L"clock. The only way to clear it is by deleting "
          L"the type.",
          L"O tempo da sessão não é apagado ao zerar o "
          L"relógio. A única forma de zerar é excluindo o "
          L"tipo.")};
}
static std::vector<std::pair<int, std::wstring>> PomoInfoItems() {
    return {
        {0, T(L"Work in focused blocks: 25 minutes of full focus, then "
              L"a 5-minute break.",
              L"Trabalhe em blocos de foco: 25 minutos de concentração "
              L"total, depois 5 minutos de pausa.")},
        {0, T(L"After 4 blocks, take a longer break (15 minutes).",
              L"Depois de 4 blocos, faça uma pausa maior (15 minutos).")},
        {1, T(L"HOW TO MAKE IT WORK", L"COMO FAZER FUNCIONAR")},
        {0, T(L"Pick one task before starting; write it down.",
              L"Escolha uma tarefa antes de começar; anote ela.")},
        {0, T(L"During focus, no phone, no tabs, no quick checks. Note "
              L"distractions on paper and return.",
              L"No foco, sem celular, sem abas, sem \"só uma olhadinha\". "
              L"Anote a distração no papel e volte.")},
        {0, T(L"On the break, actually rest: stand up, water, look away "
              L"from the screen.",
              L"Na pausa, descanse de verdade: levante, beba água, olhe "
              L"pra longe da tela.")},
        {0, T(L"If you finish early, review or plan the next block instead "
              L"of stopping.",
              L"Se terminar antes, revise ou planeje o próximo bloco em "
              L"vez de parar.")},
        {0, T(L"Adjust the times to your rhythm: 25/5 is a starting "
              L"point, not a rule.",
              L"Ajuste os tempos ao seu ritmo: 25/5 é ponto de partida, "
              L"não regra.")}};
}
static float SessInfoContentH(float cardW, float s) {
    float hs = std::min(s, g_baseScale * 1.25f);
    if (!g_hwnd) return 392 * hs;
    Graphics g(g_hwnd);
    Font* f = MakeFont(13.5f * hs / s, false);
    float h = 86 * hs + 28 * hs;
    for (const std::wstring& b : SessInfoBullets())
        h += MeasureWrappedHeight(g, b, f, cardW - 86 * hs) + 14 * hs;
    return h - 14 * hs;
}
static RectF SessInfoCardRect(float s) {
    float hs = std::min(s, g_baseScale * 1.25f);
    float cw = std::min({760 * hs, g_layoutW * 0.90f, g_layoutW - 32 * hs});
    float ch = std::min(SessInfoContentH(cw, s), g_layoutH * 0.90f);
    return RectF((g_layoutW - cw) / 2, (g_layoutH - ch) / 2, cw, ch);
}
static float PomoInfoContentH(float cardW, float s) {
    float hs = std::min(s, g_baseScale * 1.25f);
    if (!g_hwnd) return 470 * hs;
    Graphics g(g_hwnd);
    Font* f = MakeFont(13.5f * hs / s, false);
    float h = 86 * hs + 28 * hs;
    for (const auto& item : PomoInfoItems()) {
        if (item.first == 1) h += 12 * hs + 36 * hs;
        else h += MeasureWrappedHeight(g, item.second, f,
                                       cardW - 86 * hs) + 14 * hs;
    }
    return h - 14 * hs;
}
static RectF PomoInfoCardRect(float s) {
    float hs = std::min(s, g_baseScale * 1.25f);
    float cw = std::min({760 * hs, g_layoutW * 0.90f, g_layoutW - 32 * hs});
    float ch = std::min(PomoInfoContentH(cw, s), g_layoutH * 0.90f);
    return RectF((g_layoutW - cw) / 2, (g_layoutH - ch) / 2, cw, ch);
}
static void DrawInfoScrollbar(Graphics& g, const RectF& card, float s,
                              const Palette& pal, float contentH,
                              float scroll) {
    float hs = std::min(s, g_baseScale * 1.25f);
    float maxScroll = contentH - card.Height;
    if (maxScroll <= 0) return;
    float trackH = card.Height - 104 * hs;
    float thumbH = std::max(28 * hs, trackH * card.Height / contentH);
    float thumbY = card.Y + 88 * hs +
                   (trackH - thumbH) * (scroll / maxScroll);
    FillRound(g, RectF(card.GetRight() - 12 * hs, thumbY, 4 * hs, thumbH),
              2 * hs, pal.tertiary);
}

static void DrawSun(Graphics& g, float cx, float cy, float r, const Color& c) {
    Pen pen(c, 1.6f * g_scale);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    g.DrawEllipse(&pen, cx - r * 0.45f, cy - r * 0.45f, r * 0.9f, r * 0.9f);
    for (int i = 0; i < 8; ++i) {
        float a = i * 3.14159265f / 4.0f;
        float x1 = cx + cosf(a) * r * 0.72f, y1 = cy + sinf(a) * r * 0.72f;
        float x2 = cx + cosf(a) * r, y2 = cy + sinf(a) * r;
        g.DrawLine(&pen, x1, y1, x2, y2);
    }
}
static void DrawMoon(Graphics& g, float cx, float cy, float r, const Color& c, const Color& bg) {
    SolidBrush brush(c);
    g.FillEllipse(&brush, cx - r * 0.8f, cy - r * 0.8f, r * 1.6f, r * 1.6f);
    SolidBrush cut(bg);
    g.FillEllipse(&cut, cx - r * 0.25f, cy - r * 1.05f, r * 1.5f, r * 1.5f);
}

static void StyleIconPen(Pen& pen) {
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    pen.SetLineJoin(LineJoinRound);
}
static void DrawBellIcon(Graphics& g, float cx, float cy, float s,
                         const Color& c) {
    Pen pen(c, 1.4f * s); StyleIconPen(pen);
    auto P = [&](float x, float y) { return PointF(cx + x * s, cy + y * s); };
    GraphicsPath bell;
    bell.AddBezier(P(-5, 4), P(-5, -1), P(-4, -6), P(0, -6));
    bell.AddBezier(P(0, -6), P(4, -6), P(5, -1), P(5, 4));
    bell.AddLine(P(5, 4), P(-5, 4));
    g.DrawPath(&pen, &bell);
    g.DrawArc(&pen, cx - 2 * s, cy + 4 * s, 4 * s, 4 * s, 0.0f, 180.0f);
}
static void DrawSpeakerIcon(Graphics& g, float cx, float cy, float s,
                            const Color& c) {
    Pen pen(c, 1.4f * s); StyleIconPen(pen);
    auto P = [&](float x, float y) { return PointF(cx + x * s, cy + y * s); };
    PointF sp[6] = {P(-6, -2), P(-2.5f, -2), P(2, -6),
                    P(2, 6), P(-2.5f, 2), P(-6, 2)};
    g.DrawPolygon(&pen, sp, 6);
    g.DrawArc(&pen, cx + 1 * s, cy - 4.5f * s, 7 * s, 9 * s, -55.0f, 110.0f);
}

static void DrawAlarmStateIcon(Graphics& g, float cx, float cy, float s,
                               const Palette& pal) {
    Pen pen(g_alarmOn ? pal.green : pal.red, 2.0f * s); StyleIconPen(pen);
    if (g_alarmOn) {
        g.DrawLine(&pen, cx - 5 * s, cy + 0.5f * s, cx - 1.5f * s,
                   cy + 4 * s);
        g.DrawLine(&pen, cx - 1.5f * s, cy + 4 * s, cx + 5.5f * s,
                   cy - 4.5f * s);
    } else {
        g.DrawLine(&pen, cx - 4.5f * s, cy - 4.5f * s, cx + 4.5f * s,
                   cy + 4.5f * s);
        g.DrawLine(&pen, cx + 4.5f * s, cy - 4.5f * s, cx - 4.5f * s,
                   cy + 4.5f * s);
    }
}
static void DrawCopyIcon(Graphics& g, float cx, float cy, float s,
                         const Color& c) {
    Pen pen(c, 1.4f * s); StyleIconPen(pen);
    auto P = [&](float x, float y) { return PointF(cx + x * s, cy + y * s); };
    RectF sq(cx - 6 * s, cy - 3 * s, 9 * s, 9 * s);
    GraphicsPath path;
    RoundRectPath(path, sq, 1.5f * s);
    g.DrawPath(&pen, &path);
    g.DrawLine(&pen, P(-3, -3), P(-3, -6));
    g.DrawLine(&pen, P(-3, -6), P(6, -6));
    g.DrawLine(&pen, P(6, -6), P(6, 3));
    g.DrawLine(&pen, P(6, 3), P(3, 3));
}
static void DrawCheckIcon(Graphics& g, float cx, float cy, float s,
                          const Color& c) {
    Pen pen(c, 2.0f * s); StyleIconPen(pen);
    g.DrawLine(&pen, cx - 5.5f * s, cy + 0.5f * s, cx - 1.5f * s,
               cy + 4.5f * s);
    g.DrawLine(&pen, cx - 1.5f * s, cy + 4.5f * s, cx + 6 * s,
               cy - 4.5f * s);
}
static void DrawTrashIcon(Graphics& g, float cx, float cy, float s,
                          const Color& c) {
    Pen pen(c, 1.4f * s); StyleIconPen(pen);
    auto P = [&](float x, float y) { return PointF(cx + x * s, cy + y * s); };
    g.DrawLine(&pen, P(-6, -4), P(6, -4));
    g.DrawLine(&pen, P(-2.5f, -4), P(-2.5f, -7));
    g.DrawLine(&pen, P(2.5f, -4), P(2.5f, -7));
    g.DrawLine(&pen, P(-2.5f, -7), P(2.5f, -7));
    PointF bin[4] = {P(-4.5f, -4), P(-3.5f, 7), P(3.5f, 7), P(4.5f, -4)};
    g.DrawPolygon(&pen, bin, 4);
}

static void DrawPencilIcon(Graphics& g, float cx, float cy, float s,
                           const Color& c) {
    Pen pen(c, 1.4f * s); StyleIconPen(pen);
    auto P = [&](float x, float y) { return PointF(cx + x * s, cy + y * s); };
    PointF body[5] = {P(-7, 7), P(-2.7f, 6.4f), P(4, -0.4f),
                      P(0.4f, -4), P(-6.4f, 2.7f)};
    g.DrawPolygon(&pen, body, 5);
    g.DrawLine(&pen, P(-6.4f, 2.7f), P(-2.7f, 6.4f));
    g.DrawLine(&pen, P(-1.4f, -2.3f), P(2.3f, 1.4f));
}
static void DrawPlayIcon(Graphics& g, float cx, float cy, float s,
                         const Color& c) {
    SolidBrush brush(c);
    PointF tri[3] = {PointF(cx - 4 * s, cy - 6 * s),
                     PointF(cx - 4 * s, cy + 6 * s),
                     PointF(cx + 6 * s, cy)};
    g.FillPolygon(&brush, tri, 3);
}
static void DrawMiniIcon(Graphics& g, float cx, float cy, float s,
                         const Color& c, bool expand) {
    Pen pen(c, 1.6f * s);
    StyleIconPen(pen);
    const float signs[4][2] = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    for (const auto& q : signs) {
        float ox = cx + q[0] * 7 * s, oy = cy + q[1] * 7 * s;
        float ix = cx + q[0] * 2.5f * s, iy = cy + q[1] * 2.5f * s;
        if (expand) {
            PointF pts[3] = {PointF(ix, oy), PointF(ox, oy),
                             PointF(ox, iy)};
            g.DrawLines(&pen, pts, 3);
        } else {
            PointF pts[3] = {PointF(ox, iy), PointF(ix, iy),
                             PointF(ix, oy)};
            g.DrawLines(&pen, pts, 3);
        }
    }
}

static Bitmap* g_bgBmp = nullptr;
static int g_bgW = 0, g_bgH = 0;
static bool g_bgDark = true;
static float g_bgScale = 0;
static int g_bgSS = 1;
static void DrawWatermark(Graphics& g, float s, float w, float h) {
    int iw = (int)w, ih = (int)h;
    if (iw <= 0 || ih <= 0) return;
    int ss = iw <= 1280 ? 2 : 1;
    ss = g_bgBmp && g_bgW == iw && g_bgH == ih ? g_bgSS : ss;
    if (!g_bgBmp || g_bgW != iw || g_bgH != ih || g_bgDark != g_dark ||
        fabsf(g_bgScale - s) > 0.001f) {
        delete g_bgBmp;
        g_bgBmp = new Bitmap(iw * ss, ih * ss, PixelFormat32bppARGB);
        Graphics bg(g_bgBmp);
        bg.SetSmoothingMode(SmoothingModeAntiAlias);
        bg.SetPixelOffsetMode(PixelOffsetModeHalf);
        bg.SetCompositingQuality(CompositingQualityHighQuality);
        bg.Clear(Color(0, 0, 0, 0));
        Color ink = g_dark ? Color(18, 255, 255, 255) : Color(22, 0, 0, 0);
        Pen pen(ink, 1.5f);
        pen.SetStartCap(LineCapRound);
        pen.SetEndCap(LineCapRound);
        pen.SetLineJoin(LineJoinRound);
        float step = 96 * s;
        int row = 0;
        for (float y = step * 0.55f; y < h + step; y += step, ++row) {
            int col = 0;
            float x0 = (row % 2) ? step * 0.95f : step * 0.45f;
            for (float x = x0; x < w + step; x += step, ++col) {
                int kind = (col + row) % 3;
                float rot = kind == 0 ? -14.0f : kind == 1 ? 7.0f : -5.0f;
                bg.ResetTransform();
                bg.ScaleTransform((float)ss, (float)ss);
                bg.TranslateTransform(x, y);
                bg.RotateTransform(rot);
                bg.ScaleTransform(s * 0.72f, s * 0.72f);
                if (kind == 0) {
                    bg.DrawLine(&pen, -4.0f, -11.0f, 4.0f, -11.0f);
                    bg.DrawLine(&pen, -4.0f, -11.0f, -4.0f, 6.0f);
                    bg.DrawLine(&pen, 4.0f, -11.0f, 4.0f, 6.0f);
                    bg.DrawLine(&pen, -4.0f, 6.0f, 0.0f, 13.0f);
                    bg.DrawLine(&pen, 4.0f, 6.0f, 0.0f, 13.0f);
                    bg.DrawLine(&pen, -4.0f, -6.0f, 4.0f, -6.0f);
                } else if (kind == 1) {
                    GraphicsPath book;
                    book.AddBezier(0.0f, -8.0f, -5.0f, -11.0f, -10.0f, -11.0f, -14.0f, -9.0f);
                    book.AddLine(-14.0f, -9.0f, -14.0f, 9.0f);
                    book.AddBezier(-14.0f, 9.0f, -10.0f, 7.0f, -5.0f, 7.0f, 0.0f, 10.0f);
                    book.AddBezier(0.0f, 10.0f, 5.0f, 7.0f, 10.0f, 7.0f, 14.0f, 9.0f);
                    book.AddLine(14.0f, 9.0f, 14.0f, -9.0f);
                    book.AddBezier(14.0f, -9.0f, 10.0f, -11.0f, 5.0f, -11.0f, 0.0f, -8.0f);
                    bg.DrawPath(&pen, &book);
                    bg.DrawLine(&pen, 0.0f, -8.0f, 0.0f, 10.0f);
                    bg.DrawLine(&pen, -10.0f, -4.0f, -4.0f, -4.0f);
                    bg.DrawLine(&pen, -10.0f, 1.0f, -4.0f, 1.0f);
                    bg.DrawLine(&pen, 4.0f, -4.0f, 10.0f, -4.0f);
                    bg.DrawLine(&pen, 4.0f, 1.0f, 10.0f, 1.0f);
                } else {
                    RectF nb(-9, -12, 18, 24);
                    GraphicsPath path;
                    RoundRectPath(path, nb, 2.0f);
                    bg.DrawPath(&pen, &path);
                    bg.DrawLine(&pen, -4.0f, -12.0f, -4.0f, 12.0f);
                    for (int i = 0; i < 4; ++i) {
                        float yy = -8.0f + i * 5.5f;
                        bg.DrawLine(&pen, -9.0f, yy, -4.0f, yy);
                    }
                    bg.DrawLine(&pen, 0.0f, -5.0f, 6.0f, -5.0f);
                    bg.DrawLine(&pen, 0.0f, 0.0f, 6.0f, 0.0f);
                    bg.DrawLine(&pen, 0.0f, 5.0f, 4.0f, 5.0f);
                }
            }
        }
        bg.ResetTransform();
        g_bgW = iw; g_bgH = ih; g_bgDark = g_dark; g_bgScale = s; g_bgSS = ss;
    }

    GraphicsState st = g.Save();
    g.SetInterpolationMode(InterpolationModeBilinear);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    RectF clip;
    g.GetClipBounds(&clip);
    clip.Intersect(RectF(0, 0, w, h));
    if (clip.Width > 0 && clip.Height > 0)
        g.DrawImage(g_bgBmp, clip, clip.X * ss, clip.Y * ss,
                    clip.Width * ss, clip.Height * ss, UnitPixel);
    g.Restore(st);
}

typedef BOOL(WINAPI* AlphaBlendFn)(HDC, int, int, int, int, HDC, int, int,
                                   int, int, BLENDFUNCTION);
static AlphaBlendFn GetAlphaBlend() {
    static AlphaBlendFn fn = [] {
        HMODULE m = LoadLibraryW(L"msimg32.dll");
        AlphaBlendFn fn = nullptr;
        if (m) {
            FARPROC proc = GetProcAddress(m, "AlphaBlend");
            memcpy(&fn, &proc, sizeof(fn));
        }
        return fn;
    }();
    return fn;
}
static void TransCleanup() {
    if (g_transOldDC) { DeleteDC(g_transOldDC); g_transOldDC = nullptr; }
    if (g_transOldBmp) { DeleteObject(g_transOldBmp); g_transOldBmp = nullptr; }
    if (g_transNewDC) { DeleteDC(g_transNewDC); g_transNewDC = nullptr; }
    if (g_transNewBmp) { DeleteObject(g_transNewBmp); g_transNewBmp = nullptr; }
    g_transNewReady = false;
    g_transFromMode = -1;
    if (g_hwnd) KillTimer(g_hwnd, 2);
    if (g_transTimerRes) { timeEndPeriod(1); g_transTimerRes = false; }
}
static void CaptureFrame(HBITMAP& bmp, HDC& dc, int w, int h) {
    if (dc) DeleteDC(dc);
    if (bmp) DeleteObject(bmp);
    dc = CreateCompatibleDC(g_memDC);
    bmp = CreateCompatibleBitmap(g_memDC, w, h);
    SelectObject(dc, bmp);
    BitBlt(dc, 0, 0, w, h, g_memDC, 0, 0, SRCCOPY);
}

static void ComposeTransitionFrame(int w, int h) {
    float s = g_scale;
    Palette pal = GetPalette();
    Layout L = ComputeLayout((float)w, (float)h);
    float e = TransEase();
    float top = L.modeSeg.GetBottom() + 2.0f;
    int topI = (int)top;
    BitBlt(g_memDC, 0, 0, w, h, g_transOldDC, 0, 0, SRCCOPY);
    AlphaBlendFn alphaBlend = GetAlphaBlend();
    int dy = (int)((1.0f - e) * 10.0f * s);
    if (alphaBlend && e > 0.0f) {
        BLENDFUNCTION bf = {AC_SRC_OVER, 0, (BYTE)(e * 255.0f), 0};
        alphaBlend(g_memDC, 0, topI + dy, w, h - topI - dy,
                   g_transNewDC, 0, topI, w, h - topI - dy, bf);
    }

    Graphics g(g_memDC);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    RectF band(0, L.modeSeg.Y - 4 * s, (float)w, L.modeSeg.Height + 8 * s);
    {
        GraphicsState st = g.Save();
        g.SetClip(band);
        SolidBrush bgBrush(pal.bg);
        g.FillRectangle(&bgBrush, band);
        DrawWatermark(g, s, (float)w, (float)h);
        g.Restore(st);
    }
    FillRound(g, L.modeSeg, L.modeSeg.Height / 2, pal.surface);
    StrokeRound(g, L.modeSeg, L.modeSeg.Height / 2, pal.border);
    RectF btns[3] = {L.modeSwBtn, L.modeTimerBtn, L.modePomoBtn};
    RectF pill = btns[g_mode];
    if (g_transFromMode >= 0 && g_transFromMode != g_mode)
        pill.X = btns[g_transFromMode].X +
                 (btns[g_mode].X - btns[g_transFromMode].X) * e;
    FillRound(g, pill, pill.Height / 2, pal.primaryBg);
    Font* fBtn = MakeFont(14, true);
    auto segBtn = [&](const RectF& r, const std::wstring& label, bool sel) {
        DrawTextIn(g, label, fBtn,
                   (sel && e >= 0.5f) ? pal.primaryText : pal.secondary, r);
    };
    segBtn(L.modeSwBtn, T(L"Stopwatch", L"Cronômetro"), g_mode == MODE_STOPWATCH);
    segBtn(L.modeTimerBtn, T(L"Timer", L"Temporizador"), g_mode == MODE_TIMER);
    segBtn(L.modePomoBtn, L"Pomodoro", g_mode == MODE_POMODORO);
}

static void DrawBookIcon(Graphics& g, float cx, float cy, float s,
                         const Color& fg) {
    Pen pen(fg, 1.4f * s);
    pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
    pen.SetLineJoin(LineJoinRound);
    auto P = [&](float x, float y) { return PointF(cx + x * s, cy + y * s); };
    GraphicsPath book;
    book.AddBezier(P(0, -6), P(-3, -8), P(-7, -8), P(-10, -7));
    book.AddLine(P(-10, -7), P(-10, 7));
    book.AddBezier(P(-10, 7), P(-7, 6), P(-3, 6), P(0, 8));
    book.AddBezier(P(0, 8), P(3, 6), P(7, 6), P(10, 7));
    book.AddLine(P(10, 7), P(10, -7));
    book.AddBezier(P(10, -7), P(7, -8), P(3, -8), P(0, -6));
    g.DrawPath(&pen, &book);
    g.DrawLine(&pen, P(0, -6), P(0, 8));
}
static void DrawSessionPill(Graphics& g, const Layout& L, const Palette& pal,
                            float s) {
    bool hov = g_hoverBtn == BTN_SESSION_PILL || g_sessUi == SESS_DROPDOWN;
    RectF r = L.sessionPill;
    FillRound(g, r, r.Height / 2, hov ? pal.hoverBg : pal.surface);
    StrokeRound(g, r, r.Height / 2, pal.border);
    float cy = r.Y + r.Height / 2;

    RectF chip(r.X + 4 * s, cy - 12 * s, 24 * s, 24 * s);
    FillRound(g, chip, 12 * s, hov ? pal.surface : pal.hoverBg);
    StrokeRound(g, chip, 12 * s, pal.border);
    DrawBookIcon(g, chip.X + chip.Width / 2, cy, s * 0.72f, pal.secondary);

    std::wstring label = T(L"Study session:", L"Sessão de estudo:");
    while (!label.empty() && (label.back() == L':' || label.back() == L' '))
        label.pop_back();
    for (auto& c : label) c = (wchar_t)towupper(c);
    Font* fLabel = MakeFont(10.5f, false, false, true);
    Font* fName = MakeFont(13, true);
    float textX = r.X + 38 * s;
    float chevZone = 34 * s;
    float avail = r.Width - 38 * s - chevZone - 6 * s;
    float labelW = Measure(g, label, fLabel).Width + 6 * s;
    float divGap = 10 * s;
    if (labelW + divGap + 40 * s > avail) {
        labelW = std::max(0.0f, avail - divGap - 40 * s);
        DrawTextIn(g, label, fLabel, pal.tertiary,
                   RectF(textX, r.Y, labelW, r.Height),
                   StringAlignmentNear, StringAlignmentCenter, true);
    } else {
        DrawTextIn(g, label, fLabel, pal.tertiary,
                   RectF(textX, r.Y, labelW, r.Height),
                   StringAlignmentNear, StringAlignmentCenter, true);
    }
    float divX = textX + labelW + divGap / 2;
    Pen divPen(pal.border, 1.0f * s);
    g.DrawLine(&divPen, divX, cy - 8 * s, divX, cy + 8 * s);
    float nameX = textX + labelW + divGap;
    DrawTextIn(g, ActiveSessionName(), fName, pal.text,
               RectF(nameX, r.Y, r.GetRight() - chevZone - 4 * s - nameX,
                     r.Height),
               StringAlignmentNear, StringAlignmentCenter, true);

    float chevDivX = r.GetRight() - chevZone;
    g.DrawLine(&divPen, chevDivX, cy - 8 * s, chevDivX, cy + 8 * s);
    float cx = r.GetRight() - 17 * s;
    Pen pen(pal.secondary, 1.6f * s);
    pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
    pen.SetLineJoin(LineJoinRound);
    g.DrawLine(&pen, cx - 5 * s, cy - 2.5f * s, cx, cy + 2.5f * s);
    g.DrawLine(&pen, cx, cy + 2.5f * s, cx + 5 * s, cy - 2.5f * s);
}

static void DrawSessionInfoButton(Graphics& g, const Layout& L,
                                  const Palette& pal) {
    bool hov = g_hoverBtn == BTN_SESSION_INFO || g_sessHoverKind == 8 ||
               g_sessUi == SESS_INFO;
    RectF r = L.sessionInfoBtn;
    FillRound(g, r, r.Height / 2, hov ? pal.hoverBg : pal.surface);
    StrokeRound(g, r, r.Height / 2, pal.border);
    DrawTextIn(g, L"?", MakeFont(14, true), hov ? pal.text : pal.secondary,
               r);
}

static void DrawRankingButton(Graphics& g, const Layout& L,
                              const Palette& pal, float s) {
    bool hov = g_hoverBtn == BTN_RANKING || g_sessUi == SESS_RANKING;
    RectF r = L.rankingBtn;

    auto mix = [](const Color& a, const Color& b, float k) {
        return Color(255, (BYTE)(a.GetR() + (b.GetR() - a.GetR()) * k),
                     (BYTE)(a.GetG() + (b.GetG() - a.GetG()) * k),
                     (BYTE)(a.GetB() + (b.GetB() - a.GetB()) * k));
    };
    Color fill((BYTE)(g_dark ? (hov ? 30 : 18) : (hov ? 26 : 16)),
               pal.green.GetR(), pal.green.GetG(), pal.green.GetB());
    FillRound(g, r, r.Height / 2, fill);
    StrokeRound(g, r, r.Height / 2,
                mix(pal.border, pal.green, hov ? 0.28f : 0.16f));
    float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2;
    Pen pen(pal.text,
            1.6f * s);
    pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
    pen.SetLineJoin(LineJoinRound);
    auto P = [&](float x, float y) { return PointF(cx + x * s, cy + y * s); };
    GraphicsPath cup;
    cup.AddLine(P(-7, -8), P(7, -8));
    cup.AddLine(P(7, -8), P(5.5f, 0.5f));
    cup.AddBezier(P(5.5f, 0.5f), P(4.5f, 3), P(2.5f, 4), P(0, 4));
    cup.AddBezier(P(0, 4), P(-2.5f, 4), P(-4.5f, 3), P(-5.5f, 0.5f));
    cup.CloseFigure();
    g.DrawPath(&pen, &cup);
    GraphicsPath handleL, handleR;
    handleL.AddBezier(P(-7, -6), P(-11, -6), P(-11, -0.5f), P(-5.8f, -0.5f));
    handleR.AddBezier(P(7, -6), P(11, -6), P(11, -0.5f), P(5.8f, -0.5f));
    g.DrawPath(&pen, &handleL);
    g.DrawPath(&pen, &handleR);
    g.DrawLine(&pen, P(0, 4), P(0, 7.5f));
    g.DrawLine(&pen, P(-5, 9), P(5, 9));
}

static void DrawSessionRow(Graphics& g, const RectF& r, int idx, bool selected,
                           bool hovered, bool showIcons, const Palette& pal,
                           float s, Font* fRowSemi, Font* fSmall) {
    if (selected || hovered) FillRound(g, r, 10 * s, pal.hoverBg);
    if (selected) StrokeRound(g, r, 10 * s, pal.border);
    float tx = r.X + 14 * s;
    if (selected) {
        float cx = tx + 6 * s, cy = r.Y + r.Height / 2;
        Pen pen(pal.green, 2.0f * s);
        pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
        pen.SetLineJoin(LineJoinRound);
        g.DrawLine(&pen, cx - 6 * s, cy, cx - 2 * s, cy + 4.5f * s);
        g.DrawLine(&pen, cx - 2 * s, cy + 4.5f * s, cx + 6.5f * s, cy - 5 * s);
    }
    tx += 24 * s;
    std::wstring name = idx < 0 ? T(L"Free", L"Livre") : g_sessions[idx].name;
    float iconsW = (showIcons && idx >= 0) ? 64 * s : 0;
    float totalsW = idx >= 0 ? 112 * s : 0;
    DrawTextIn(g, name, fRowSemi, pal.text,
               RectF(tx, r.Y, r.Width - (tx - r.X) - iconsW - totalsW - 10 * s,
                     r.Height),
               StringAlignmentNear);
    if (idx >= 0) {
        const Session& se = g_sessions[idx];
        float rx = r.GetRight() - iconsW - 12 * s;
        DrawTextIn(g, SessFormatMs(se.totalMs), fRowSemi, pal.text,
                   RectF(rx - 112 * s, r.Y + 2 * s, 112 * s, 19 * s),
                   StringAlignmentFar);
        DrawTextIn(g, std::wstring(T(L"today ", L"hoje ")) +
                          SessFormatMs(SessTodayMs(se)),
                   fSmall, pal.tertiary,
                   RectF(rx - 112 * s, r.GetBottom() - 17 * s, 112 * s,
                         15 * s),
                   StringAlignmentFar);
    } else {
        DrawTextIn(g, T(L"counts nothing", L"não conta nada"), fSmall,
                   pal.tertiary,
                   RectF(r.GetRight() - 130 * s, r.Y, 118 * s, r.Height),
                   StringAlignmentFar);
    }
    if (showIcons && idx >= 0) {
        float pcx = r.GetRight() - 46 * s, tcx = r.GetRight() - 18 * s;
        float cy = r.Y + r.Height / 2;
        bool ph = g_sessHoverKind == 3 && g_sessHoverIdx == idx;
        bool th = g_sessHoverKind == 4 && g_sessHoverIdx == idx;
        if (ph) FillRound(g, RectF(pcx - 13 * s, cy - 13 * s, 26 * s, 26 * s),
                          7 * s, pal.surface);
        if (th) FillRound(g, RectF(tcx - 13 * s, cy - 13 * s, 26 * s, 26 * s),
                          7 * s, pal.surface);
        DrawPencilIcon(g, pcx, cy, s, ph ? pal.text : pal.tertiary);
        {
            Pen pen(th ? pal.red : pal.tertiary, 1.4f * s);
            pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
            pen.SetLineJoin(LineJoinRound);
            auto P = [&](float x, float y) {
                return PointF(tcx + x * s, cy + y * s);
            };
            g.DrawLine(&pen, P(-6, -4), P(6, -4));
            g.DrawLine(&pen, P(-2.5f, -4), P(-2.5f, -7));
            g.DrawLine(&pen, P(2.5f, -4), P(2.5f, -7));
            g.DrawLine(&pen, P(-2.5f, -7), P(2.5f, -7));
            PointF bin[4] = {P(-4.5f, -4), P(-3.5f, 7), P(3.5f, 7), P(4.5f, -4)};
            g.DrawPolygon(&pen, bin, 4);
        }
    }
}
static void DrawSessButton(Graphics& g, const RectF& r,
                           const std::wstring& label, bool primary,
                           bool hovered, const Palette& pal, float s,
                           Font* fBtn) {
    FillRound(g, r, 10 * s,
              primary ? (hovered ? pal.primaryHover : pal.primaryBg)
                      : (hovered ? pal.hoverBg : pal.bg));
    if (!primary) StrokeRound(g, r, 10 * s, pal.border);
    DrawTextIn(g, label, fBtn, primary ? pal.primaryText : pal.text, r);
}

static void SessChartTipClear() {
    g_chartTipBar = -1;
    g_chartTipSess = -1;
    g_chartTipPinned = false;
}
static Color SessChartSegColor(const Palette& pal, size_t i) {
    static const Color kSeg[8] = {
        Color(255, 80, 227, 194), Color(255, 108, 178, 245),
        Color(255, 177, 140, 255), Color(255, 255, 184, 107),
        Color(255, 255, 126, 182), Color(255, 77, 208, 216),
        Color(255, 245, 215, 110), Color(255, 156, 204, 101)};
    Color c = i == 0 ? pal.green : kSeg[i % 8];
    if (!g_dark && i != 0)
        c = Color(255, (BYTE)(c.GetR() * 0.82f),
                  (BYTE)(c.GetG() * 0.82f), (BYTE)(c.GetB() * 0.82f));
    return c;
}

struct SessChartSegRect {
    int bar = -1;
    int sess = -1;
    long long value = 0;
    RectF rect;
};
static std::vector<SessChartSegRect> SessChartSegmentRects(
    const RectF& card, float s, const std::vector<SessChartBar>& bars) {
    std::vector<SessChartSegRect> out;
    int nb = (int)bars.size();
    if (nb == 0) return out;
    float ms = SessModalScale(s);
    long long maxMs = 0;
    for (const auto& b : bars) maxMs = std::max(maxMs, b.total);
    if (maxMs <= 0) return out;
    RectF plot = SessRankingPlotRect(card, s);
    float baseY = plot.GetBottom() - 24 * ms;
    float topY = plot.Y + 20 * ms;
    float slotW = plot.Width / (float)nb;
    float barW = std::min(42 * ms, slotW * 0.58f);
    for (int d = 0; d < nb; ++d) {
        if (bars[d].total <= 0) continue;
        float x = plot.X + slotW * (d + 0.5f) - barW / 2;
        float totalH =
            (baseY - topY) * (float)bars[d].total / (float)maxMs;
        float y = baseY;
        for (size_t i = 0; i < g_sessions.size(); ++i) {
            long long v = bars[d].segs[i];
            if (v <= 0) continue;
            float segH = totalH * (float)v / (float)bars[d].total;
            out.push_back({d, (int)i, v,
                           RectF(x, y - segH, barW, segH)});
            y -= segH;
        }
    }
    return out;
}

static bool SessChartSegmentAt(const RectF& card, float s, float x,
                               float y, int& bar, int& sess) {
    float ms = SessModalScale(s);
    auto segs = SessChartSegmentRects(card, s, SessChartBars());
    for (const auto& sg : segs)
        if (Inside(sg.rect, x, y)) {
            bar = sg.bar; sess = sg.sess; return true;
        }
    for (const auto& sg : segs) {
        RectF r(sg.rect.X - 2 * ms, sg.rect.Y - 3 * ms,
                sg.rect.Width + 4 * ms, sg.rect.Height + 6 * ms);
        if (Inside(r, x, y)) {
            bar = sg.bar; sess = sg.sess; return true;
        }
    }
    return false;
}

static bool SessChartTipUpdate(float s, float x, float y, bool click) {
    RectF card = SessRankingCard(s);
    bool overControl =
        Inside(SessRankingPeriodRect(card, s), x, y) ||
        Inside(SessRankingExportRect(card, s), x, y) ||
        (g_chartPeriodOpen &&
         Inside(SessRankingPeriodMenuRect(card, s), x, y)) ||
        (g_rankingExportOpen &&
         Inside(SessRankingExportMenuRect(card, s), x, y));
    int bar = -1, sess = -1;
    bool hit = !overControl && Inside(card, x, y) &&
               SessChartSegmentAt(card, s, x, y, bar, sess);
    if (click) {
        if (!hit) {
            bool had = g_chartTipBar >= 0;
            SessChartTipClear();
            return had;
        }
        g_chartTipBar = bar;
        g_chartTipSess = sess;
        g_chartTipX = x;
        g_chartTipY = y;
        g_chartTipPinned = true;
        return true;
    }
    if (hit) {
        bool changed = bar != g_chartTipBar || sess != g_chartTipSess ||
                       x != g_chartTipX || y != g_chartTipY;
        g_chartTipBar = bar;
        g_chartTipSess = sess;
        g_chartTipX = x;
        g_chartTipY = y;
        return changed;
    }
    if (g_chartTipPinned) return false;
    bool had = g_chartTipBar >= 0;
    SessChartTipClear();
    return had;
}

static void DrawRankingChartTooltip(Graphics& g, const RectF& card,
                                    float s, const Palette& pal) {
    if (g_chartTipBar < 0 || g_chartTipSess < 0 ||
        g_chartTipSess >= (int)g_sessions.size())
        return;
    auto bars = SessChartBars();
    if (g_chartTipBar >= (int)bars.size()) return;
    long long value = bars[g_chartTipBar].segs[(size_t)g_chartTipSess];
    if (value <= 0) return;
    float ms = SessModalScale(s), ratio = ms / s;
    Font* fName = MakeFont(13 * ratio, true);
    Font* fTime = MakeFont(13 * ratio, false);
    std::wstring name = g_sessions[g_chartTipSess].name;
    std::wstring time = SessFormatMs(value);
    float nameW = Measure(g, name, fName).Width;
    float timeW = Measure(g, time, fTime).Width;

    float w = 12 * ms + 10 * ms + 8 * ms + nameW + 8 * ms + timeW +
              12 * ms;
    w = std::min(w, card.Width - 16 * ms);
    float h = 38 * ms;
    float x = g_chartTipX + 14 * ms;
    float y = g_chartTipY - h - 12 * ms;
    if (y < card.Y + 8 * ms) y = g_chartTipY + 16 * ms;
    x = std::max(card.X + 8 * ms,
                 std::min(x, card.GetRight() - 8 * ms - w));
    y = std::max(card.Y + 8 * ms,
                 std::min(y, card.GetBottom() - 8 * ms - h));
    RectF tip(x, y, w, h);
    FillRound(g, RectF(tip.X, tip.Y + 4 * ms, tip.Width, tip.Height),
              10 * ms, Color(90, 0, 0, 0));
    FillRound(g, tip, 10 * ms, pal.hoverBg);
    StrokeRound(g, tip, 10 * ms, pal.border);
    float cy = tip.Y + tip.Height / 2;
    FillRound(g, RectF(tip.X + 12 * ms, cy - 5 * ms, 10 * ms, 10 * ms),
              5 * ms, SessChartSegColor(pal, (size_t)g_chartTipSess));
    float avail = w - 12 * ms - 10 * ms - 8 * ms - 8 * ms - timeW -
                  12 * ms;
    DrawTextIn(g, name, fName, pal.text,
               RectF(tip.X + 30 * ms, tip.Y, std::max(avail, 0.0f),
                     tip.Height),
               StringAlignmentNear);
    DrawTextIn(g, time, fTime, pal.secondary,
               RectF(tip.GetRight() - 12 * ms - timeW, tip.Y, timeW,
                     tip.Height),
               StringAlignmentFar);
}

static void DrawRankingChart(Graphics& g, const RectF& card, float s,
                             const Palette& pal) {
    float ms = SessModalScale(s), ratio = ms / s;
    RectF right = SessRankingRightRect(card, s);
    float hx = right.X;
    float sectionY = SessRankingSectionY(card, s);
    {
        Pen pen(pal.border, 1.0f * ms);
        if (SessRankingTwoCol(card, s)) {

            float dx = SessRankingLeftRect(card, s).GetRight() + 16 * ms;
            g.DrawLine(&pen, dx, card.Y + 92 * ms, dx,
                       card.GetBottom() - 24 * ms);
        } else {
            g.DrawLine(&pen, hx, sectionY - 10 * ms, right.GetRight(),
                       sectionY - 10 * ms);
        }
    }

    RectF periodBtn = SessRankingPeriodRect(card, s);
    DrawTextIn(g, SessChartPeriodLabel(g_chartPeriod),
               MakeFont(15.5f * ratio, true, true), pal.text,
               RectF(hx, sectionY, periodBtn.X - hx - 10 * ms, 30 * ms),
               StringAlignmentNear);
    auto bars = SessChartBars();
    int nb = (int)bars.size();
    long long maxMs = 0;
    for (const auto& b : bars) maxMs = std::max(maxMs, b.total);
    RectF plot = SessRankingPlotRect(card, s);
    float baseY = plot.GetBottom() - 24 * ms;
    float topY = plot.Y + 20 * ms;
    {
        Color grid = pal.border;
        grid = Color(g_dark ? 110 : 160, grid.GetR(), grid.GetG(),
                     grid.GetB());
        Pen pen(grid, 1.0f * ms);
        pen.SetDashStyle(DashStyleDash);
        g.DrawLine(&pen, plot.X, topY, plot.GetRight(), topY);
        Pen base(pal.border, 1.0f * ms);
        g.DrawLine(&base, plot.X, baseY, plot.GetRight(), baseY);
    }

    auto segRects = SessChartSegmentRects(card, s, bars);
    size_t segIdx = 0;
    int tallest = 0;
    for (int d = 1; d < nb; ++d)
        if (bars[d].total > bars[tallest].total) tallest = d;
    float slotW = plot.Width / (float)nb;

    float barW = std::min(42 * ms, slotW * 0.58f);
    float barR = std::min(5 * ms, barW / 2);
    Font* fVal = MakeFont(12 * ratio, true);
    Font* fDay = MakeFont(nb > 13 ? 10.5f * ratio : 11.5f * ratio, false);
    Font* fDaySemi =
        MakeFont(nb > 13 ? 10.5f * ratio : 11.5f * ratio, true);
    for (int d = 0; d < nb; ++d) {
        float cx = plot.X + slotW * (d + 0.5f);
        float x = cx - barW / 2;
        bool isToday = bars[d].current;
        if (bars[d].total > 0 && maxMs > 0) {
            float totalH = (baseY - topY) * (float)bars[d].total /
                           (float)maxMs;
            RectF bar(x, baseY - totalH, barW, totalH);
            GraphicsState st = g.Save();
            GraphicsPath clip;
            RoundRectPath(clip, bar, barR);
            clip.AddRectangle(RectF(x, baseY - barR, barW, barR));
            g.SetClip(&clip);
            while (segIdx < segRects.size() &&
                   segRects[segIdx].bar == d) {
                const SessChartSegRect& sg = segRects[segIdx++];
                SolidBrush brush(
                    SessChartSegColor(pal, (size_t)sg.sess));
                g.FillRectangle(&brush, sg.rect.X, sg.rect.Y,
                                sg.rect.Width, sg.rect.Height + 1);
                if (sg.bar == g_chartTipBar &&
                    sg.sess == g_chartTipSess) {

                    Color glow = g_dark ? Color(80, 255, 255, 255)
                                        : Color(70, 0, 0, 0);
                    SolidBrush glowBrush(glow);
                    g.FillRectangle(&glowBrush, sg.rect.X, sg.rect.Y,
                                    sg.rect.Width, sg.rect.Height);
                    Pen pen(pal.text, 1.6f * ms);
                    float inset = 0.8f * ms;
                    g.DrawRectangle(
                        &pen, sg.rect.X + inset, sg.rect.Y + inset,
                        sg.rect.Width - 2 * inset,
                        std::max(sg.rect.Height - 2 * inset, 1.0f));
                }
            }
            g.Restore(st);
            if (isToday) {
                GraphicsPath outline;
                RoundRectPath(outline, bar, barR);
                Pen pen(pal.green, 1.6f * ms);
                g.DrawPath(&pen, &outline);
            }
            if (d == tallest || isToday) {
                float vw = std::max(slotW, 52 * ms);
                DrawTextIn(g, SessChartFormatMs(bars[d].total), fVal,
                           isToday ? pal.green : pal.secondary,
                           RectF(cx - vw / 2, bar.Y - 20 * ms, vw,
                                 18 * ms));
            }
        } else {
            Color tick = pal.tertiary;
            tick = Color(110, tick.GetR(), tick.GetG(), tick.GetB());
            FillRound(g, RectF(x, baseY - 2.5f * ms, barW, 2.5f * ms),
                      1.25f * ms, tick);
        }
        if (bars[d].showLabel) {
            float lw = std::max(slotW, 44 * ms);
            DrawTextIn(g, bars[d].label, isToday ? fDaySemi : fDay,
                       isToday ? pal.green : pal.tertiary,
                       RectF(cx - lw / 2, baseY + 5 * ms, lw, 18 * ms));
        }
    }

    RectF btn = SessRankingExportRect(card, s);
    bool enabled = !g_sessions.empty();
    bool hov = enabled && (g_sessHoverKind == 14 || g_rankingExportOpen);
    FillRound(g, btn, btn.Height / 2, hov ? pal.hoverBg : pal.surface);
    Color border = pal.border;
    if (!enabled)
        border = Color(110, border.GetR(), border.GetG(), border.GetB());
    StrokeRound(g, btn, btn.Height / 2, border);
    std::wstring label = T(L"Export", L"Exportar");
    Font* fChip = MakeFont(13 * ratio, true);
    float lw = Measure(g, label, fChip).Width;
    float groupW = 16 * ms + 7 * ms + lw + 7 * ms + 10 * ms;
    float gx = btn.X + (btn.Width - groupW) / 2;
    Color fg = !enabled ? Color(110, pal.tertiary.GetR(),
                                pal.tertiary.GetG(), pal.tertiary.GetB())
                        : hov ? pal.text : pal.secondary;
    float icx = gx + 8 * ms, icy = btn.Y + btn.Height / 2;
    Pen pen(fg, 1.4f * ms);
    pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
    pen.SetLineJoin(LineJoinRound);
    auto P = [&](float px, float py) {
        return PointF(icx + px * ms, icy + py * ms);
    };
    g.DrawLine(&pen, P(0, -6), P(0, 3));
    g.DrawLine(&pen, P(-3.5f, 0), P(0, 3.5f));
    g.DrawLine(&pen, P(3.5f, 0), P(0, 3.5f));
    g.DrawLine(&pen, P(-6, 3), P(-6, 6));
    g.DrawLine(&pen, P(-6, 6), P(6, 6));
    g.DrawLine(&pen, P(6, 6), P(6, 3));
    DrawTextIn(g, label, fChip, fg,
               RectF(gx + 23 * ms, btn.Y, lw + 4, btn.Height),
               StringAlignmentNear);

    float chx = gx + 23 * ms + lw + 12 * ms;
    float dir = 1.0f;
    g.DrawLine(&pen, chx - 4 * ms, icy - 2 * ms * dir, chx,
               icy + 2.5f * ms * dir);
    g.DrawLine(&pen, chx, icy + 2.5f * ms * dir, chx + 4 * ms,
               icy - 2 * ms * dir);

    bool phov = g_sessHoverKind == 16 || g_chartPeriodOpen;
    FillRound(g, periodBtn, periodBtn.Height / 2,
              phov ? pal.hoverBg : pal.surface);
    StrokeRound(g, periodBtn, periodBtn.Height / 2, pal.border);
    Font* fPeriod = MakeFont(12 * ratio, true);
    DrawTextIn(g, SessChartPeriodLabel(g_chartPeriod), fPeriod,
               phov ? pal.text : pal.secondary,
               RectF(periodBtn.X + 12 * ms, periodBtn.Y,
                     periodBtn.Width - 32 * ms, periodBtn.Height),
               StringAlignmentNear);
    float pcx = periodBtn.GetRight() - 14 * ms;
    float pcy = periodBtn.Y + periodBtn.Height / 2;
    float pdir = g_chartPeriodOpen ? -1.0f : 1.0f;
    Pen ppen(phov ? pal.text : pal.secondary, 1.4f * ms);
    ppen.SetStartCap(LineCapRound); ppen.SetEndCap(LineCapRound);
    ppen.SetLineJoin(LineJoinRound);
    g.DrawLine(&ppen, pcx - 4 * ms, pcy - 2 * ms * pdir, pcx,
               pcy + 2.5f * ms * pdir);
    g.DrawLine(&ppen, pcx, pcy + 2.5f * ms * pdir, pcx + 4 * ms,
               pcy - 2 * ms * pdir);
}

static void DrawRankingPeriodMenu(Graphics& g, const RectF& card, float s,
                                  const Palette& pal) {
    if (!g_chartPeriodOpen) return;
    float ms = SessModalScale(s), ratio = ms / s;
    RectF menu = SessRankingPeriodMenuRect(card, s);
    FillRound(g, RectF(menu.X, menu.Y + 4 * ms, menu.Width, menu.Height),
              12 * ms, Color(90, 0, 0, 0));
    FillRound(g, menu, 12 * ms, pal.surface);
    StrokeRound(g, menu, 12 * ms, pal.border);
    for (int i = 0; i < 4; ++i) {
        RectF item = SessRankingPeriodItemRect(card, s, i);
        bool hov = g_sessHoverKind == 17 && g_sessHoverIdx == i;
        bool sel = i == g_chartPeriod;
        if (hov) FillRound(g, item, 8 * ms, pal.hoverBg);
        if (sel) {
            float cx = item.X + 15 * ms, cy = item.Y + item.Height / 2;
            Pen pen(pal.green, 1.8f * ms);
            pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
            pen.SetLineJoin(LineJoinRound);
            g.DrawLine(&pen, cx - 4.5f * ms, cy, cx - 1.5f * ms,
                       cy + 3.5f * ms);
            g.DrawLine(&pen, cx - 1.5f * ms, cy + 3.5f * ms,
                       cx + 5 * ms, cy - 4 * ms);
        }
        DrawTextIn(g, SessChartPeriodLabel(i),
                   MakeFont(12.5f * ratio, sel),
                   sel || hov ? pal.text : pal.secondary,
                   RectF(item.X + 28 * ms, item.Y,
                         item.Width - 28 * ms, item.Height),
                   StringAlignmentNear);
    }
}

static void DrawRankingExportMenu(Graphics& g, const RectF& card, float s,
                                  const Palette& pal) {
    if (!g_rankingExportOpen || g_sessions.empty()) return;
    float ms = SessModalScale(s), ratio = ms / s;
    RectF menu = SessRankingExportMenuRect(card, s);
    FillRound(g, RectF(menu.X, menu.Y + 4 * ms, menu.Width, menu.Height),
              12 * ms, Color(90, 0, 0, 0));
    FillRound(g, menu, 12 * ms, pal.surface);
    StrokeRound(g, menu, 12 * ms, pal.border);
    RectF item = SessRankingExportItemRect(card, s);
    bool hov = g_sessHoverKind == 15;
    if (hov) FillRound(g, item, 8 * ms, pal.hoverBg);
    DrawTextIn(g, L"CSV", MakeFont(13 * ratio, true),
               hov ? pal.text : pal.secondary,
               RectF(item.X + 14 * ms, item.Y, item.Width - 14 * ms,
                     item.Height),
               StringAlignmentNear);
}
static void PaintSessionUi(Graphics& g, const Layout& L, const Palette& pal,
                           float s, float w, float h, Font* fBtn,
                           Font* fSmall, Font* fRow, Font* fRowSemi) {
    SessSync();
    if (g_sessUi == SESS_DROPDOWN) {
        RectF panel = SessPanelRect(L.sessionPill, s);
        FillRound(g, RectF(panel.X, panel.Y + 4 * s, panel.Width, panel.Height),
                  14 * s, Color(90, 0, 0, 0));
        FillRound(g, panel, 14 * s, pal.surface);
        StrokeRound(g, panel, 14 * s, pal.border);
        GraphicsState st = g.Save();
        g.SetClip(RectF(panel.X + 1, panel.Y + 1, panel.Width - 2,
                        panel.Height - 2));
        int total = SessListCount() + 1;
        for (int row = 0; row < total; ++row) {
            RectF r = SessRowRect(panel, row, s);
            if (r.GetBottom() < panel.Y || r.Y > panel.GetBottom()) continue;
            if (row == total - 1) {
                bool hov = g_sessHoverKind == 5;
                if (hov) FillRound(g, r, 10 * s, pal.hoverBg);
                float cx = r.X + 20 * s, cy = r.Y + r.Height / 2;
                Pen pen(pal.secondary, 1.8f * s);
                pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
                g.DrawLine(&pen, cx - 6 * s, cy, cx + 6 * s, cy);
                g.DrawLine(&pen, cx, cy - 6 * s, cx, cy + 6 * s);
                DrawTextIn(g, T(L"New session", L"Nova sessão"), fRowSemi,
                           pal.secondary,
                           RectF(r.X + 38 * s, r.Y, r.Width, r.Height),
                           StringAlignmentNear);
            } else {
                int idx = row - 1;
                DrawSessionRow(g, r, idx, idx == g_activeSession,
                               g_sessHoverKind == 2 && g_sessHoverIdx == idx,
                               true, pal, s, fRowSemi, fSmall);
            }
        }
        g.Restore(st);
        return;
    }
    SolidBrush dim(Color(165, 0, 0, 0));
    g.FillRectangle(&dim, 0.0f, 0.0f, w, h);
    if (g_sessUi == SESS_RANKING) {
        float ms = SessModalScale(s), ratio = ms / s;
        Font* fTitleM = MakeFont(21 * ratio, true, true);
        Font* fSubM = MakeFont(12.5f * ratio, false);
        Font* fRowSemiM = MakeFont(15 * ratio, true);
        Font* fTotalM = MakeFont(16 * ratio, true);
        Font* fSmallM = MakeFont(11.5f * ratio, false);
        RectF card = SessRankingCard(s);
        FillRound(g, card, 18 * ms, pal.surface);
        StrokeRound(g, card, 18 * ms, pal.border);
        float hx = card.X + 24 * ms;
        DrawTextIn(g, T(L"Session ranking", L"Ranking de sessões"), fTitleM,
                   pal.text,
                   RectF(hx, card.Y + 16 * ms, card.Width - 104 * ms,
                         34 * ms),
                   StringAlignmentNear);
        DrawTextIn(g,
                   T(L"Longest total time first",
                     L"Maior tempo total primeiro"),
                   fSubM, pal.secondary,
                   RectF(hx, card.Y + 50 * ms, card.Width - 104 * ms,
                         22 * ms),
                   StringAlignmentNear);
        RectF closeBtn = SessRankingCloseRect(card, s);
        if (g_sessHoverKind == 12)
            FillRound(g, closeBtn, 8 * ms, pal.hoverBg);
        {
            float cx = closeBtn.X + closeBtn.Width / 2;
            float cy = closeBtn.Y + closeBtn.Height / 2;
            Pen pen(pal.secondary, 1.7f * ms);
            pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
            g.DrawLine(&pen, cx - 6 * ms, cy - 6 * ms, cx + 6 * ms,
                       cy + 6 * ms);
            g.DrawLine(&pen, cx + 6 * ms, cy - 6 * ms, cx - 6 * ms,
                       cy + 6 * ms);
        }
        if (g_sessions.empty()) {
            RectF left = SessRankingLeftRect(card, s);
            DrawTextIn(g,
                       T(L"No sessions yet. Create a session to start "
                         L"ranking your study time.",
                         L"Nenhuma sessão ainda. Crie uma sessão para "
                         L"começar o ranking do seu tempo de estudo."),
                       MakeFont(14.5f * ratio, false), pal.secondary,
                       RectF(left.X + 12 * ms, left.Y + 20 * ms,
                             left.Width - 24 * ms, 96 * ms),
                       StringAlignmentCenter, StringAlignmentNear);
            DrawRankingChart(g, card, s, pal);
            DrawRankingChartTooltip(g, card, s, pal);
            DrawRankingExportMenu(g, card, s, pal);
            DrawRankingPeriodMenu(g, card, s, pal);
            return;
        }
        std::vector<int> order = SessRankingOrder();
        int vis = SessRankingVisible(s);
        g_rankScroll = std::max(
            0, std::min(g_rankScroll, (int)order.size() - vis));
        RectF left = SessRankingLeftRect(card, s);
        GraphicsState st = g.Save();
        g.SetClip(RectF(left.X - 4 * ms, left.Y - 4 * ms,
                        left.Width + 8 * ms,
                        (vis * 62.0f - 6.0f) * ms + 8 * ms));
        for (int row = 0; row < (int)order.size(); ++row) {
            RectF r = SessRankingRow(card, row, s);
            if (r.GetBottom() < left.Y ||
                r.Y > left.Y + (vis * 62.0f - 6.0f) * ms) continue;
            int idx = order[row];
            const Session& se = g_sessions[idx];
            if (idx == g_activeSession) {
                FillRound(g, r, 12 * ms, pal.hoverBg);
                StrokeRound(g, r, 12 * ms, pal.border);
            }
            wchar_t pos[16];
            swprintf(pos, 16, L"#%d", row + 1);
            DrawTextIn(g, pos, fRowSemiM,
                       row == 0 ? pal.green : pal.tertiary,
                       RectF(r.X + 14 * ms, r.Y + 6 * ms, 46 * ms,
                             25 * ms),
                       StringAlignmentNear);
            DrawTextIn(g, se.name, fRowSemiM, pal.text,
                       RectF(r.X + 60 * ms, r.Y + 6 * ms,
                             r.Width - 60 * ms - 148 * ms, 25 * ms),
                       StringAlignmentNear);
            DrawTextIn(g, SessFormatMs(SessDisplayTotalMs(idx)), fTotalM,
                       pal.text,
                       RectF(r.GetRight() - 148 * ms, r.Y + 6 * ms,
                             134 * ms, 25 * ms),
                       StringAlignmentFar);
            DrawTextIn(g,
                       std::wstring(T(L"today ", L"hoje ")) +
                           SessFormatMs(SessDisplayTodayMs(idx)) + L"  ·  " +
                           SessStartsText(se.starts),
                       fSmallM, pal.tertiary,
                       RectF(r.X + 60 * ms, r.Y + 32 * ms,
                             r.Width - 74 * ms, 19 * ms),
                       StringAlignmentNear);
        }
        g.Restore(st);
        if ((int)order.size() > vis) {
            float trackY = left.Y;
            float trackH = (vis * 62.0f - 6.0f) * ms;
            float thumbH = trackH * vis / (float)order.size();
            float thumbY = trackY + (trackH - thumbH) * g_rankScroll /
                                        (float)(order.size() - vis);
            FillRound(g, RectF(left.GetRight() + 6 * ms, trackY, 4 * ms,
                               trackH),
                      2 * ms, pal.track);
            FillRound(g, RectF(left.GetRight() + 6 * ms, thumbY, 4 * ms,
                               thumbH),
                      2 * ms, pal.tertiary);
        }
        {

            long long sumTotal = 0, sumToday = 0, sumStarts = 0;
            for (int i = 0; i < (int)g_sessions.size(); ++i) {
                sumTotal += SessDisplayTotalMs(i);
                sumToday += SessDisplayTodayMs(i);
                sumStarts += g_sessions[i].starts;
            }
            RectF tr = SessRankingTotalRect(card, s);
            Pen divider(pal.border, 1.0f * ms);
            g.DrawLine(&divider, tr.X, tr.Y - 5 * ms, tr.GetRight(),
                       tr.Y - 5 * ms);
            FillRound(g, tr, 12 * ms, pal.hoverBg);
            StrokeRound(g, tr, 12 * ms, pal.border);
            FillRound(g, RectF(tr.X + 9 * ms, tr.Y + 10 * ms, 3 * ms,
                               tr.Height - 20 * ms),
                      1.5f * ms, pal.green);
            DrawTextIn(g, T(L"Total", L"Total"), fRowSemiM, pal.text,
                       RectF(tr.X + 22 * ms, tr.Y + 6 * ms,
                             tr.Width - 22 * ms - 148 * ms, 25 * ms),
                       StringAlignmentNear);
            DrawTextIn(g, SessFormatMs(sumTotal), fTotalM, pal.text,
                       RectF(tr.GetRight() - 148 * ms, tr.Y + 6 * ms,
                             134 * ms, 25 * ms),
                       StringAlignmentFar);
            DrawTextIn(g,
                       std::wstring(T(L"today ", L"hoje ")) +
                           SessFormatMs(sumToday) + L"  ·  " +
                           SessStartsText(sumStarts),
                       fSmallM, pal.secondary,
                       RectF(tr.X + 22 * ms, tr.Y + 32 * ms,
                             tr.Width - 36 * ms, 19 * ms),
                       StringAlignmentNear);
        }
        DrawRankingChart(g, card, s, pal);
        DrawRankingChartTooltip(g, card, s, pal);
        DrawRankingExportMenu(g, card, s, pal);
        DrawRankingPeriodMenu(g, card, s, pal);
        return;
    }
    if (g_sessUi == SESS_EDIT) {
        RectF card = SessCardRect(400, 216, s);
        FillRound(g, card, 16 * s, pal.surface);
        StrokeRound(g, card, 16 * s, pal.border);
        float hx = card.X + 24 * s;
        DrawTextIn(g, g_editIdx < 0 ? T(L"New session", L"Nova sessão")
                                    : T(L"Rename session", L"Renomear sessão"),
                   MakeFont(16, true, true), pal.text,
                   RectF(hx, card.Y + 16 * s, card.Width - 48 * s, 30 * s),
                   StringAlignmentNear);
        RectF input(hx, card.Y + 58 * s, card.Width - 48 * s, 46 * s);
        FillRound(g, input, 10 * s, pal.bg);
        StrokeRound(g, input, 10 * s, g_editError ? pal.red : pal.text, 1.4f);
        bool empty = g_editText.empty();
        std::wstring shown = empty
            ? T(L"Session name, e.g. Mathematics",
                L"Nome da sessão, ex.: Matemática")
            : g_editText;
        float textX = input.X + 14 * s;
        float avail = input.Width - 28 * s;
        float caretW = empty ? 0
            : Measure(g, g_editText.substr(0, g_editCaret), fRow).Width;
        float offset = caretW > avail - 4 * s
                           ? caretW - avail + 4 * s : 0;
        GraphicsState clipState = g.Save();
        g.SetClip(RectF(input.X + 6 * s, input.Y + 2 * s,
                        input.Width - 12 * s, input.Height - 4 * s));
        if (!empty && g_editAnchor != g_editCaret) {
            float x1 = textX - offset +
                Measure(g, g_editText.substr(0, EditSelStart()), fRow).Width;
            float x2 = textX - offset +
                Measure(g, g_editText.substr(0, EditSelEnd()), fRow).Width;
            Color sel = pal.green;
            sel = Color(g_dark ? 90 : 70, sel.GetR(), sel.GetG(), sel.GetB());
            SolidBrush brush(sel);
            g.FillRectangle(&brush, x1, input.Y + 8 * s, x2 - x1,
                            input.Height - 16 * s);
        }
        DrawTextIn(g, shown, fRow, empty ? pal.tertiary : pal.text,
                   RectF(textX - offset, input.Y,
                         avail + offset + 200 * s, input.Height),
                   StringAlignmentNear);
        if (g_editBlink) {
            Pen pen(pal.text, 1.6f * s);
            float cy = input.Y + input.Height / 2;
            float cx = textX - offset + caretW;
            g.DrawLine(&pen, cx + 1 * s, cy - 11 * s, cx + 1 * s,
                       cy + 11 * s);
        }
        g.Restore(clipState);
        if (g_editError)
            DrawTextIn(g, g_editErrorText, fSmall, pal.red,
                       RectF(hx, card.Y + 110 * s, card.Width - 48 * s, 18 * s),
                       StringAlignmentNear);
        float bw = (card.Width - 48 * s - 10 * s) / 2;
        float y = card.GetBottom() - 24 * s - 42 * s;
        DrawSessButton(g, RectF(hx, y, bw, 42 * s), T(L"Cancel", L"Cancelar"),
                       false, g_sessHoverKind == 10, pal, s, fBtn);
        DrawSessButton(g, RectF(hx + bw + 10 * s, y, bw, 42 * s),
                       g_editIdx < 0 ? T(L"Create", L"Criar")
                                     : T(L"Save", L"Salvar"),
                       true, g_sessHoverKind == 6, pal, s, fBtn);
        return;
    }
    if (g_sessUi == SESS_DELETE) {
        RectF card = SessCardRect(400, 196, s);
        FillRound(g, card, 16 * s, pal.surface);
        StrokeRound(g, card, 16 * s, pal.border);
        float hx = card.X + 24 * s;
        DrawTextIn(g, T(L"Delete session?", L"Excluir sessão?"),
                   MakeFont(16, true, true), pal.text,
                   RectF(hx, card.Y + 16 * s, card.Width - 48 * s, 30 * s),
                   StringAlignmentNear);
        std::wstring name = g_deleteIdx >= 0 &&
                                    g_deleteIdx < (int)g_sessions.size()
                                ? g_sessions[g_deleteIdx].name : L"";
        std::wstring msg = T(L"“%s” and its recorded time will be removed.",
                             L"“%s” e o tempo registrado dela serão removidos.");
        size_t pos = msg.find(L"%s");
        if (pos != std::wstring::npos) msg.replace(pos, 2, name);
        DrawTextIn(g, msg, fRow, pal.secondary,
                   RectF(hx, card.Y + 56 * s, card.Width - 48 * s, 44 * s),
                   StringAlignmentNear, StringAlignmentNear);
        float bw = (card.Width - 48 * s - 10 * s) / 2;
        float y = card.GetBottom() - 24 * s - 42 * s;
        DrawSessButton(g, RectF(hx, y, bw, 42 * s), T(L"Cancel", L"Cancelar"),
                       false, g_sessHoverKind == 10, pal, s, fBtn);
        RectF delBtn(hx + bw + 10 * s, y, bw, 42 * s);
        FillRound(g, delBtn, 10 * s, pal.red);
        DrawTextIn(g, T(L"Delete session", L"Excluir"), fBtn,
                   Color(255, 255, 255, 255), delBtn);
        return;
    }
    if (g_sessUi == SESS_INFO) {
        RectF card = SessInfoCardRect(s);
        float hs = std::min(s, g_baseScale * 1.25f);
        float k = hs / s;
        FillRound(g, card, 16 * hs, pal.surface);
        StrokeRound(g, card, 16 * hs, pal.border);
        float pad = 34 * hs;
        float hx = card.X + pad, hw = card.Width - pad * 2;
        DrawTextIn(g, T(L"What are sessions?", L"Para que servem as sessões?"),
                   MakeFont(21 * k, true, true), pal.text,
                   RectF(hx, card.Y + 22 * hs, hw - 50 * hs, 34 * hs),
                   StringAlignmentNear);
        RectF closeBtn(card.GetRight() - 52 * hs, card.Y + 18 * hs,
                       34 * hs, 30 * hs);
        if (g_sessHoverKind == 12) FillRound(g, closeBtn, 7 * hs, pal.hoverBg);
        float cx = closeBtn.X + closeBtn.Width / 2;
        float cy = closeBtn.Y + closeBtn.Height / 2;
        Pen pen(pal.secondary, 1.6f * hs);
        pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
        g.DrawLine(&pen, cx - 5 * hs, cy - 5 * hs, cx + 5 * hs, cy + 5 * hs);
        g.DrawLine(&pen, cx + 5 * hs, cy - 5 * hs, cx - 5 * hs, cy + 5 * hs);
        {
            Pen div(pal.border, 1.0f);
            g.DrawLine(&div, hx, card.Y + 70 * hs, hx + hw, card.Y + 70 * hs);
        }
        float contentH = SessInfoContentH(card.Width, s);
        float maxScroll = std::max(0.0f, contentH - card.Height);
        g_infoScroll = std::clamp(g_infoScroll, 0.0f, maxScroll);
        float y = card.Y + 86 * hs - g_infoScroll;
        GraphicsState clipState = g.Save();
        g.SetClip(RectF(card.X + 4 * hs, card.Y + 78 * hs,
                        card.Width - 8 * hs, card.Height - 90 * hs));
        Font* fBody = MakeFont(13.5f * k, false);
        for (const std::wstring& text : SessInfoBullets()) {
            SolidBrush dotBrush(pal.green);
            float dotR = 2.2f * hs;
            g.FillEllipse(&dotBrush, hx + 3 * hs - dotR, y + 8 * hs - dotR,
                          dotR * 2, dotR * 2);
            float textW = hw - 18 * hs;
            float textH = MeasureWrappedHeight(g, text, fBody, textW);
            DrawTextIn(g, text, fBody, pal.secondary,
                       RectF(hx + 18 * hs, y, textW, textH + 4 * hs),
                       StringAlignmentNear, StringAlignmentNear);
            y += textH + 14 * hs;
        }
        g.Restore(clipState);
        DrawInfoScrollbar(g, card, s, pal, contentH, g_infoScroll);
        return;
    }
}

static void SessHit(const Layout& L, float s, float x, float y, int& kind,
                    int& idx) {
    kind = 0; idx = -2;
    if (g_sessUi == SESS_DROPDOWN) {
        if (Inside(L.sessionPill, x, y)) { kind = 1; return; }
        if (Inside(L.sessionInfoBtn, x, y)) { kind = 8; return; }
        if (Inside(L.rankingBtn, x, y)) { kind = 13; return; }
        RectF panel = SessPanelRect(L.sessionPill, s);
        if (!Inside(panel, x, y)) return;
        int total = SessListCount() + 1;
        for (int row = 0; row < total; ++row) {
            RectF r = SessRowRect(panel, row, s);
            if (!Inside(r, x, y)) continue;
            if (row == total - 1) { kind = 5; return; }
            idx = row - 1;
            if (idx >= 0 && x > r.GetRight() - 60 * s) {
                kind = x > r.GetRight() - 32 * s ? 4 : 3;
                return;
            }
            kind = 2;
            return;
        }
        return;
    }
    if (g_sessUi == SESS_RANKING) {
        RectF card = SessRankingCard(s);
        if (g_chartPeriodOpen) {
            for (int i = 0; i < 4; ++i)
                if (Inside(SessRankingPeriodItemRect(card, s, i), x, y)) {
                    kind = 17; idx = i; return;
                }
        }
        if (g_rankingExportOpen && !g_sessions.empty() &&
            Inside(SessRankingExportItemRect(card, s), x, y))
            kind = 15;
        else if (Inside(SessRankingPeriodRect(card, s), x, y))
            kind = 16;
        else if (!g_sessions.empty() &&
                 Inside(SessRankingExportRect(card, s), x, y))
            kind = 14;
        else if (Inside(SessRankingCloseRect(card, s), x, y) ||
                 !Inside(card, x, y))
            kind = 12;
        return;
    }
    if (g_sessUi == SESS_EDIT || g_sessUi == SESS_DELETE) {
        RectF card = SessCardRect(400, g_sessUi == SESS_EDIT ? 216 : 196, s);
        float hx = card.X + 24 * s;
        float bw = (card.Width - 48 * s - 10 * s) / 2;
        float yy = card.GetBottom() - 24 * s - 42 * s;
        if (Inside(RectF(hx, yy, bw, 42 * s), x, y)) { kind = 10; return; }
        if (Inside(RectF(hx + bw + 10 * s, yy, bw, 42 * s), x, y)) {
            kind = g_sessUi == SESS_EDIT ? 6 : 11;
            return;
        }
        return;
    }
    if (g_sessUi == SESS_INFO) {
        RectF card = SessInfoCardRect(s);
        float hs = std::min(s, g_baseScale * 1.25f);
        if (Inside(RectF(card.GetRight() - 52 * hs, card.Y + 18 * hs, 34 * hs,
                         30 * hs), x, y)) kind = 12;
        return;
    }
}

static void DrawLangMenu(Graphics& g, const Layout& L, float s,
                         const Palette& pal) {
    if (!g_langOpen) return;
    RectF menu = LangMenuRect(L, s);
    FillRound(g, RectF(menu.X, menu.Y + 4 * s, menu.Width, menu.Height),
              12 * s, Color(90, 0, 0, 0));
    FillRound(g, menu, 12 * s, pal.surface);
    StrokeRound(g, menu, 12 * s, pal.border);
    for (int i = 0; i < UI_LANG_COUNT; ++i) {
        RectF item = LangMenuItemRect(L, s, i);
        bool hov = g_langHover == i;
        bool sel = i == g_lang;
        if (hov) FillRound(g, item, 8 * s, pal.hoverBg);
        if (sel) {
            float cx = item.X + 15 * s, cy = item.Y + item.Height / 2;
            Pen pen(pal.green, 1.8f * s);
            pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
            pen.SetLineJoin(LineJoinRound);
            g.DrawLine(&pen, cx - 4.5f * s, cy, cx - 1.5f * s,
                       cy + 3.5f * s);
            g.DrawLine(&pen, cx - 1.5f * s, cy + 3.5f * s,
                       cx + 5 * s, cy - 4 * s);
        }
        DrawTextIn(g, kLangNames[i], MakeFont(13, sel),
                   sel || hov ? pal.text : pal.secondary,
                   RectF(item.X + 28 * s, item.Y,
                         item.Width - 28 * s - 38 * s, item.Height),
                   StringAlignmentNear);
        DrawTextIn(g, kLangCodes[i], MakeFont(11, true), pal.tertiary,
                   RectF(item.GetRight() - 38 * s, item.Y, 26 * s,
                         item.Height),
                   StringAlignmentFar);
    }
}
static void PaintMini(Graphics& g, const Layout& L, const Palette& pal,
                      float s, float w, float h, long long displayMs) {
    bool timeUp = g_mode == MODE_TIMER &&
                  (g_alarmRinging || g_timerFinished);
    std::wstring label;
    Color labelColor = pal.secondary;
    if (timeUp) {
        label = T(L"TIME IS UP", L"TEMPO ESGOTADO");
        labelColor = pal.red;
    } else if (g_mode == MODE_POMODORO) {
        label = ActiveSessionName() + L" \u00b7 " +
                (g_pomoPhase == PHASE_FOCUS ? T(L"FOCUS", L"FOCO")
                 : g_pomoPhase == PHASE_BREAK ? T(L"BREAK", L"PAUSA")
                 : T(L"LONG BREAK", L"PAUSA LONGA"));
    } else {
        label = ActiveSessionName() + L" \u00b7 " +
                (g_mode == MODE_TIMER ? T(L"Timer", L"Temporizador")
                                      : T(L"Stopwatch", L"Cron\u00f4metro"));
    }
    DrawTextIn(g, label, MakeFont(11.5f, true), labelColor,
               RectF(44 * s, 6 * s, w - 88 * s, 26 * s),
               StringAlignmentCenter, StringAlignmentCenter, true);

    std::wstring mainPart, centisPart;
    FormatParts(displayMs, mainPart, centisPart);
    bool showCentis = g_mode == MODE_STOPWATCH;
    float fit = 1.0f;
    Font* fT = MakeFont(54, true);
    Font* fC = MakeFont(27, false);
    SizeF mainSize = Measure(g, mainPart, fT);
    SizeF centisSize = showCentis ? Measure(g, centisPart, fC)
                                  : SizeF(0, 0);
    float maxW = w - 28 * s;
    if (mainSize.Width + centisSize.Width > maxW) {
        fit = maxW / (mainSize.Width + centisSize.Width);
        fT = MakeFont(54 * fit, true);
        fC = MakeFont(27 * fit, false);
        mainSize = Measure(g, mainPart, fT);
        if (showCentis) centisSize = Measure(g, centisPart, fC);
    }
    float totalW = mainSize.Width + centisSize.Width;
    float cx = w / 2.0f;
    float cy = (34 * s + L.miniPlayBtn.Y - 4 * s) / 2.0f;
    Color timeColor = g_alarmRinging && g_mode == MODE_TIMER &&
                              g_flashPhase
                          ? pal.red
                          : pal.text;
    DrawTextIn(g, mainPart, fT, timeColor,
               RectF(cx - totalW / 2, cy - 34 * s * fit,
                     mainSize.Width + 2, 68 * s * fit),
               StringAlignmentNear);
    if (showCentis)
        DrawTextIn(g, centisPart, fC, pal.tertiary,
                   RectF(cx - totalW / 2 + mainSize.Width,
                         cy - 34 * s * fit + 28 * s * fit,
                         centisSize.Width + 2, 40 * s * fit),
                   StringAlignmentNear);

    {
        RectF r = L.miniPlayBtn;
        bool enabled = ButtonEnabled(BTN_MINI_PLAY);
        bool hov = enabled && (g_hoverBtn == BTN_MINI_PLAY ||
                               g_pressedBtn == BTN_MINI_PLAY);
        Color fill;
        Color fg;
        if (g_alarmRinging && g_mode == MODE_TIMER) {
            fill = pal.red;
            fg = Color(255, 255, 255, 255);
        } else {
            fill = hov ? pal.primaryHover : pal.primaryBg;
            fg = pal.primaryText;
        }
        if (!enabled) {
            fill = Color(110, fill.GetR(), fill.GetG(), fill.GetB());
            fg = Color(110, fg.GetR(), fg.GetG(), fg.GetB());
        }
        SolidBrush brush(fill);
        g.FillEllipse(&brush, r);
        float icx = r.X + r.Width / 2, icy = r.Y + r.Height / 2;
        bool running = g_mode == MODE_TIMER ? g_timerRunning
                       : g_mode == MODE_POMODORO ? g_pomoRunning
                                                 : g_running;
        SolidBrush iconBrush(fg);
        if (g_alarmRinging && g_mode == MODE_TIMER) {
            g.FillRectangle(&iconBrush, icx - 6 * s, icy - 6 * s,
                            12 * s, 12 * s);
        } else if (running) {
            g.FillRectangle(&iconBrush, icx - 6.5f * s, icy - 7.5f * s,
                            4.5f * s, 15 * s);
            g.FillRectangle(&iconBrush, icx + 2 * s, icy - 7.5f * s,
                            4.5f * s, 15 * s);
        } else {
            PointF tri[3] = {PointF(icx - 4.5f * s, icy - 8 * s),
                             PointF(icx - 4.5f * s, icy + 8 * s),
                             PointF(icx + 8 * s, icy)};
            g.FillPolygon(&iconBrush, tri, 3);
        }
    }

    {
        bool hov = g_hoverBtn == BTN_MINI_CLOSE;
        if (hov) FillRound(g, L.miniCloseBtn, 7 * s,
                           Color(255, 232, 17, 35));
        float cx = L.miniCloseBtn.X + L.miniCloseBtn.Width / 2;
        float cy = L.miniCloseBtn.Y + L.miniCloseBtn.Height / 2;
        Pen pen(hov ? Color(255, 255, 255, 255) : pal.secondary,
                1.6f * s);
        StyleIconPen(pen);
        g.DrawLine(&pen, cx - 5 * s, cy - 5 * s, cx + 5 * s,
                   cy + 5 * s);
        g.DrawLine(&pen, cx + 5 * s, cy - 5 * s, cx - 5 * s,
                   cy + 5 * s);
    }
    {
        bool hov = g_hoverBtn == BTN_MINI_EXIT;
        if (hov) FillRound(g, L.miniExitBtn, 7 * s, pal.hoverBg);
        DrawMiniIcon(g, L.miniExitBtn.X + L.miniExitBtn.Width / 2,
                     L.miniExitBtn.Y + L.miniExitBtn.Height / 2, s,
                     hov ? pal.text : pal.secondary, true);
    }

    if (g_alarmRinging && g_flashPhase) {
        Pen flashPen(pal.red, 3.0f);
        g.DrawRectangle(&flashPen, 1.5f, 1.5f, w - 3.0f, h - 3.0f);
    } else {
        Pen borderPen(pal.border, 1.0f);
        g.DrawRectangle(&borderPen, 0.5f, 0.5f, w - 1.0f, h - 1.0f);
    }
}
static void Paint(HWND hwnd) {

    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right, h = rc.bottom;
    if (w <= 0 || h <= 0) return;

    if (!g_memDC) g_memDC = CreateCompatibleDC(nullptr);
    if (g_memW != w || g_memH != h) {
        if (g_memBmp) { SelectObject(g_memDC, g_memOld); DeleteObject(g_memBmp); }
        HDC screen = GetDC(hwnd);
        g_memBmp = CreateCompatibleBitmap(screen, w, h);
        ReleaseDC(hwnd, screen);
        g_memOld = (HBITMAP)SelectObject(g_memDC, g_memBmp);
        g_memW = w; g_memH = h;
    }

    if (g_transFromMode >= 0 && g_transNewReady && g_transOldBmp &&
        g_transOldW == w && g_transOldH == h && !g_helpOpen &&
        !g_pomoInfoOpen && !g_soundOpen && !g_langOpen &&
        g_sessUi == SESS_NONE) {
        ComposeTransitionFrame(w, h);
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        BitBlt(dc, 0, 0, w, h, g_memDC, 0, 0, SRCCOPY);
        EndPaint(hwnd, &ps);
        return;
    }
    if (g_transFromMode >= 0 && (g_transOldW != w || g_transOldH != h))
        TransCleanup();
    RECT upd = {0, 0, w, h};
    GetUpdateRect(hwnd, &upd, FALSE);

    float s = g_scale;
    Palette pal = GetPalette();
    Layout L = ComputeLayout((float)w, (float)h);
    long long elapsed = ElapsedMs();
    long long timerLeft = TimerRemainingMs();
    long long pomoLeft = PomoRemainingMs();
    long long displayMs = (g_mode == MODE_TIMER) ? timerLeft
                          : (g_mode == MODE_POMODORO) ? pomoLeft : elapsed;

    if (g_mini) {
        Graphics g(g_memDC);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.SetClip(RectF((float)upd.left, (float)upd.top,
                        (float)(upd.right - upd.left),
                        (float)(upd.bottom - upd.top)));
        SolidBrush bgBrush(pal.bg);
        g.FillRectangle(&bgBrush, (float)upd.left, (float)upd.top,
                        (float)(upd.right - upd.left),
                        (float)(upd.bottom - upd.top));
        PaintMini(g, L, pal, s, (float)w, (float)h, displayMs);
    } else {
        Graphics g(g_memDC);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);

        g.SetClip(RectF((float)upd.left, (float)upd.top,
                        (float)(upd.right - upd.left),
                        (float)(upd.bottom - upd.top)));

        SolidBrush bgBrush(pal.bg);
        g.FillRectangle(&bgBrush, (float)upd.left, (float)upd.top,
                        (float)(upd.right - upd.left),
                        (float)(upd.bottom - upd.top));

        DrawWatermark(g, s, (float)w, (float)h);

        {
            Pen borderPen(pal.border, 1.0f);
            g.DrawRectangle(&borderPen, 0.5f, 0.5f, w - 1.0f, h - 1.0f);
        }

        Font* fHeader = MakeFont(14, true);
        Font* fSmall = MakeFont(11, false);
        Font* fSmallSemi = MakeFont(11, true);
        Font* fBtn = MakeFont(14, true);
        Font* fTime = MakeFont(46, true);
        Font* fCentis = MakeFont(22, false);
        Font* fRow = MakeFont(13.5f, false);
        Font* fRowSemi = MakeFont(13.5f, true);
        Font* fField = MakeFont(27, true);

        {

            float tx = L.pad, ty = L.titleH / 2;
            float cx = tx + 8 * s, cy = ty + 1.5f * s, r = 7 * s;
            Pen iconPen(pal.text, 1.8f * s);
            iconPen.SetStartCap(LineCapRound);
            iconPen.SetEndCap(LineCapRound);
            g.DrawEllipse(&iconPen, cx - r, cy - r, r * 2, r * 2);
            g.DrawLine(&iconPen, cx, cy, cx + 3.5f * s, cy - 3.5f * s);
            SolidBrush iconBrush(pal.text);
            g.FillEllipse(&iconBrush, cx - 1.4f * s, cy - 1.4f * s, 2.8f * s, 2.8f * s);
            FillRound(g, RectF(cx - 3.5f * s, ty - 10.5f * s, 7 * s, 3 * s), 1.5f * s, pal.text);
            float titleW = std::min(
                160 * s, std::max(0.0f, L.langBtn.X - tx - 32 * s));
            Font* fTitle = fHeader;
            float titleTextW = Measure(g, L"Study Timer", fTitle).Width;
            if (titleTextW > titleW && titleW > 0)
                fTitle = MakeFont(14 * titleW / titleTextW, true);
            DrawTextIn(g, L"Study Timer", fTitle, pal.text,
                       RectF(tx + 24 * s, 0, titleW, L.titleH),
                       StringAlignmentNear);
        }

        {
            bool hov = g_hoverBtn == BTN_LANG || g_langOpen;
            if (hov) FillRound(g, L.langBtn, 7 * s, pal.hoverBg);
            DrawTextIn(g, kLangCodes[LangIdx()], fBtn,
                       hov ? pal.text : pal.secondary,
                       RectF(L.langBtn.X + 2 * s, L.langBtn.Y,
                             L.langBtn.Width - 20 * s, L.langBtn.Height));
            float chx = L.langBtn.GetRight() - 13 * s;
            float chy = L.langBtn.Y + L.langBtn.Height / 2;
            float dir = g_langOpen ? -1.0f : 1.0f;
            Pen pen(hov ? pal.text : pal.secondary, 1.4f * s);
            pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
            pen.SetLineJoin(LineJoinRound);
            g.DrawLine(&pen, chx - 4 * s, chy - 2 * s * dir, chx,
                       chy + 2.5f * s * dir);
            g.DrawLine(&pen, chx, chy + 2.5f * s * dir, chx + 4 * s,
                       chy - 2 * s * dir);
        }

        {
            bool hov = g_hoverBtn == BTN_HELP;
            if (hov || g_helpOpen) FillRound(g, L.helpBtn, 7 * s, pal.hoverBg);
            DrawTextIn(g, T(L"Help", L"Ajuda"), fBtn,
                       hov || g_helpOpen ? pal.text : pal.secondary, L.helpBtn);
        }

        {
            bool hov = g_hoverBtn == BTN_THEME;
            FillRound(g, L.themeBtn, L.themeBtn.Height / 2, hov ? pal.hoverBg : pal.surface);
            StrokeRound(g, L.themeBtn, L.themeBtn.Height / 2, pal.border);
            float cx = L.themeBtn.X + L.themeBtn.Width / 2;
            float cy = L.themeBtn.Y + L.themeBtn.Height / 2;
            if (g_dark) DrawSun(g, cx, cy, 8 * s, pal.text);
            else DrawMoon(g, cx, cy, 8 * s, pal.text, hov ? pal.hoverBg : pal.surface);
        }

        {
            bool hov = g_hoverBtn == BTN_MINI;
            if (hov) FillRound(g, L.miniBtn, 7 * s, pal.hoverBg);
            DrawMiniIcon(g, L.miniBtn.X + L.miniBtn.Width / 2,
                         L.miniBtn.Y + L.miniBtn.Height / 2, s,
                         hov ? pal.text : pal.secondary, false);
        }

        {
            struct IconBtn { RectF r; int id; };
            IconBtn icons[3] = {{L.minBtn, BTN_MIN},
                                {L.maxBtn, BTN_MAX}, {L.closeBtn, BTN_CLOSE}};
            for (auto& ib : icons) {
                bool hov = g_hoverBtn == ib.id;
                if (hov) {
                    Color c = (ib.id == BTN_CLOSE) ? Color(255, 232, 17, 35) : pal.hoverBg;
                    FillRound(g, ib.r, 7 * s, c);
                }
                float cx = ib.r.X + ib.r.Width / 2, cy = ib.r.Y + ib.r.Height / 2;
                Color fg = (hov && ib.id == BTN_CLOSE) ? Color(255, 255, 255, 255) : pal.secondary;
                if (ib.id == BTN_MAX) {

                    Pen pen(fg, 1.6f * s);
                    pen.SetLineJoin(LineJoinRound);
                    if (g_fullscreen || IsZoomed(g_hwnd)) {
                        float q = 9.0f * s;
                        g.DrawRectangle(&pen, cx - 2.5f * s, cy - 6.5f * s, q, q);
                        SolidBrush fill(hov ? pal.hoverBg : pal.bg);
                        g.FillRectangle(&fill, cx - 6.5f * s, cy - 2.5f * s, q, q);
                        g.DrawRectangle(&pen, cx - 6.5f * s, cy - 2.5f * s, q, q);
                    } else {
                        g.DrawRectangle(&pen, cx - 5.5f * s, cy - 5.5f * s,
                                        11.0f * s, 11.0f * s);
                    }
                } else if (ib.id == BTN_MIN) {
                    Pen pen(fg, 1.6f * s);
                    pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
                    g.DrawLine(&pen, cx - 6 * s, cy, cx + 6 * s, cy);
                } else {
                    Pen pen(fg, 1.6f * s);
                    pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
                    g.DrawLine(&pen, cx - 5 * s, cy - 5 * s, cx + 5 * s, cy + 5 * s);
                    g.DrawLine(&pen, cx + 5 * s, cy - 5 * s, cx - 5 * s, cy + 5 * s);
                }
            }
        }

        DrawSessionPill(g, L, pal, s);
        DrawSessionInfoButton(g, L, pal);
        DrawRankingButton(g, L, pal, s);

        {
            FillRound(g, L.modeSeg, L.modeSeg.Height / 2, pal.surface);
            StrokeRound(g, L.modeSeg, L.modeSeg.Height / 2, pal.border);

            {
                RectF btns[3] = {L.modeSwBtn, L.modeTimerBtn, L.modePomoBtn};
                RectF pill = btns[g_mode];
                if (g_transFromMode >= 0 && g_transFromMode != g_mode) {
                    float e = TransEase();
                    pill.X = btns[g_transFromMode].X +
                             (btns[g_mode].X - btns[g_transFromMode].X) * e;
                }
                FillRound(g, pill, pill.Height / 2, pal.primaryBg);
            }
            auto segBtn = [&](const RectF& r, int id, const std::wstring& label, bool selected) {
                if (!selected && g_hoverBtn == id)
                    FillRound(g, r, r.Height / 2, pal.hoverBg);
                bool lit = selected && TransEase() >= 0.5f;
                Font* fSeg = fBtn;
                float labelW = Measure(g, label, fSeg).Width;
                if (labelW > r.Width - 12 * s)
                    fSeg = MakeFont(14 * (r.Width - 12 * s) / labelW,
                                    true);
                DrawTextIn(g, label, fSeg,
                           lit ? pal.primaryText : pal.secondary, r);
            };
            segBtn(L.modeSwBtn, BTN_MODE_SW, T(L"Stopwatch", L"Cronômetro"), g_mode == MODE_STOPWATCH);
            segBtn(L.modeTimerBtn, BTN_MODE_TIMER, T(L"Timer", L"Temporizador"), g_mode == MODE_TIMER);
            segBtn(L.modePomoBtn, BTN_MODE_POMO, L"Pomodoro", g_mode == MODE_POMODORO);
        }

        {
            float penW = 6 * s;
            RectF ring = L.ring;
            ring.Inflate(-penW, -penW);

            RectF disc = L.ring;
            disc.Inflate(-penW / 2, -penW / 2);
            SolidBrush discBrush(pal.bg);
            g.FillEllipse(&discBrush, disc);
            Pen trackPen(pal.track, penW);
            g.DrawEllipse(&trackPen, ring);
            float sweep;
            Color arcColor = pal.text;
            if (g_mode == MODE_TIMER) {
                float frac = g_timerDurationMs > 0
                                 ? (float)timerLeft / (float)g_timerDurationMs : 0.0f;
                sweep = frac * 360.0f;
                if (g_alarmRinging) arcColor = pal.red;
                else if (g_timerRunning && timerLeft <= 10000) arcColor = pal.red;
            } else if (g_mode == MODE_POMODORO) {
                long long dur = PomoPhaseDurationMs();
                sweep = dur > 0 ? (float)pomoLeft / (float)dur * 360.0f : 0.0f;
                if (g_pomoRunning && pomoLeft <= 10000) arcColor = pal.red;
                else if (g_pomoPhase != PHASE_FOCUS) arcColor = pal.green;
            } else {
                sweep = (float)(elapsed % 60000) / 60000.0f * 360.0f;
            }
            if (displayMs > 0 && sweep > 0.5f) {
                Pen arcPen(arcColor, penW);
                arcPen.SetStartCap(LineCapRound);
                arcPen.SetEndCap(LineCapRound);
                g.DrawArc(&arcPen, ring, -90.0f, sweep);
            }

            SolidBrush tickBrush(pal.tertiary);
            float cx = L.ring.X + L.ring.Width / 2, cy = L.ring.Y + L.ring.Height / 2;
            float rad = L.ring.Width / 2 - 16 * s;
            for (int i = 0; i < 4; ++i) {
                float a = i * 3.14159265f / 2.0f - 3.14159265f / 2.0f;
                float x = cx + cosf(a) * rad, y = cy + sinf(a) * rad;
                g.FillEllipse(&tickBrush, x - 1.6f * s, y - 1.6f * s, 3.2f * s, 3.2f * s);
            }
        }

        {
            float cx = L.ring.X + L.ring.Width / 2;
            float cy = L.ring.Y + L.ring.Height / 2;
            std::wstring status;
            Color statusColor = pal.secondary;
            if (g_mode == MODE_POMODORO) {
                status = g_pomoPhase == PHASE_FOCUS ? T(L"FOCUS", L"FOCO")
                         : g_pomoPhase == PHASE_BREAK ? T(L"BREAK", L"PAUSA")
                         : T(L"LONG BREAK", L"PAUSA LONGA");
                statusColor = !g_pomoRunning ? pal.secondary
                              : g_pomoPhase == PHASE_FOCUS ? pal.green : pal.text;
            } else if (g_mode == MODE_TIMER) {
                if (g_alarmRinging || g_timerFinished) {
                    status = T(L"TIME IS UP", L"TEMPO ESGOTADO");
                    statusColor = pal.red;
                } else if (g_timerRunning) {
                    status = T(L"COUNTING", L"CONTANDO");
                    statusColor = pal.green;
                } else if (timerLeft != g_timerDurationMs) status = T(L"PAUSED", L"PAUSADO");
                else status = T(L"READY", L"PRONTO");
            } else {
                status = g_running ? T(L"RUNNING", L"EM ANDAMENTO")
                         : (elapsed > 0 ? T(L"PAUSED", L"PAUSADO")
                                        : T(L"READY", L"PRONTO"));
                if (g_running) statusColor = pal.green;
            }
            SizeF stSize = Measure(g, status, fSmallSemi);
            float dotR = 3.5f * s;
            float groupW = dotR * 2 + 7 * s + stSize.Width;
            float sx = cx - groupW / 2;
            float sy = cy - 56 * s;
            SolidBrush dotBrush(statusColor);
            g.FillEllipse(&dotBrush, sx, sy - dotR, dotR * 2, dotR * 2);
            DrawTextIn(g, status, fSmallSemi, pal.secondary,
                       RectF(sx + dotR * 2 + 7 * s, sy - 10 * s, stSize.Width + 4, 20 * s),
                       StringAlignmentNear);

            std::wstring mainPart, centisPart;
            FormatParts(displayMs, mainPart, centisPart);

            Font* fT = fTime;
            Font* fC = fCentis;
            SizeF mainSize = Measure(g, mainPart, fT);
            SizeF centisSize = Measure(g, centisPart, fC);
            float maxW = L.ring.Width * 0.78f;
            float fit = 1.0f;
            if (mainSize.Width + centisSize.Width > maxW) {
                fit = maxW / (mainSize.Width + centisSize.Width);
                fT = MakeFont(46 * fit, true);
                fC = MakeFont(22 * fit, false);
                mainSize = Measure(g, mainPart, fT);
                centisSize = Measure(g, centisPart, fC);
            }
            float totalW = mainSize.Width + centisSize.Width;
            float tx = cx - totalW / 2;
            float ty = cy - 30 * s * fit;
            DrawTextIn(g, mainPart, fT, pal.text,
                       RectF(tx, ty, mainSize.Width + 2, 60 * s * fit),
                       StringAlignmentNear);
            DrawTextIn(g, centisPart, fC, pal.tertiary,
                       RectF(tx + mainSize.Width, ty + 22 * s * fit,
                             centisSize.Width + 2, 34 * s * fit),
                       StringAlignmentNear);

            std::wstring sub;
            if (g_mode == MODE_POMODORO) {
                if (g_pomoRunning) {
                    std::time_t endT = std::time(nullptr) + (std::time_t)(pomoLeft / 1000);
                    std::tm tmv;
                    tmv = *std::localtime(&endT);
                    wchar_t buf[64];
                    swprintf(buf, 64, T(L"Ends at %02d:%02d", L"Termina às %02d:%02d"), tmv.tm_hour, tmv.tm_min);
                    sub = buf;
                }
            } else if (g_mode == MODE_TIMER) {
                if (g_timerRunning) {
                    std::time_t endT = std::time(nullptr) + (std::time_t)(timerLeft / 1000);
                    std::tm tmv;
                    tmv = *std::localtime(&endT);
                    wchar_t buf[64];
                    swprintf(buf, 64, T(L"Ends at %02d:%02d", L"Termina às %02d:%02d"), tmv.tm_hour, tmv.tm_min);
                    sub = buf;
                }
            } else if (!g_laps.empty()) {
                long long currentLap = elapsed - g_laps.back();
                sub = std::wstring(T(L"Current marker  ", L"Marcador atual  ")) + FormatFull(currentLap);
            }
            DrawTextIn(g, sub, fSmall, pal.secondary,
                       RectF(cx - 150 * s, cy + 36 * s, 300 * s, 20 * s));
            if (g_mode == MODE_POMODORO) {
                int done = g_pomoPhase == PHASE_FOCUS ? g_pomoCycle - 1
                                                      : g_pomoCycle;
                float dotR = 4 * s, gap = 16 * s;
                float dx = cx - gap * 1.5f, dy = cy + 66 * s;
                for (int i = 0; i < 4; ++i) {
                    float dcx = dx + i * gap;
                    if (i < done) {
                        SolidBrush b(pal.text);
                        g.FillEllipse(&b, dcx - dotR, dy - dotR, dotR * 2, dotR * 2);
                    } else if (i == done && g_pomoPhase == PHASE_FOCUS) {
                        Pen pen(pal.text, 1.4f * s);
                        g.DrawEllipse(&pen, dcx - dotR, dy - dotR, dotR * 2, dotR * 2);
                    } else {
                        SolidBrush b(pal.track);
                        g.FillEllipse(&b, dcx - dotR, dy - dotR, dotR * 2, dotR * 2);
                    }
                }
            }
        }

        bool hoverPass = false;
        auto drawButton = [&](const RectF& r, int id, const std::wstring& label, bool primary) {
            if ((g_hoverBtn == id) != hoverPass) return;
            bool enabled = ButtonEnabled(id);
            bool hov = g_hoverBtn == id && enabled;
            float amt = (id >= 0 && id < 64) ? g_btnAmt[id] : 0.0f;
            float k = 1.0f + 0.05f * amt;
            float ss = s * k;
            RectF rr(r.X + r.Width * (1 - k) / 2, r.Y + r.Height * (1 - k) / 2,
                     r.Width * k, r.Height * k);
            if (amt > 0.01f) {
                FillRound(g, RectF(rr.X, rr.Y + 3 * s, rr.Width, rr.Height),
                          8 * ss, Color((BYTE)(70 * amt), 0, 0, 0));
            }
            Color fill, fg;
            if (primary && g_alarmRinging && g_mode == MODE_TIMER) {
                fill = pal.red;
                fg = Color(255, 255, 255, 255);
            } else if (primary) {
                fill = hov ? pal.primaryHover : pal.primaryBg;
                fg = pal.primaryText;
            } else {
                fill = hov ? pal.hoverBg : pal.surface;
                fg = pal.text;
            }
            if (!enabled) fg = Color(110, fg.GetR(), fg.GetG(), fg.GetB());
            FillRound(g, rr, 8 * ss, fill);
            if (!primary) StrokeRound(g, rr, 8 * ss, pal.border);
            float iconSpace = (id == BTN_MAIN) ? 22 * ss : 0;
            Font* fBtnScaled = amt != 0.0f ? MakeFont(14 * k, true) : nullptr;
            Font* fUse = fBtnScaled ? fBtnScaled : fBtn;
            SizeF labelSize = Measure(g, label, fUse);
            if (iconSpace + labelSize.Width > rr.Width - 10 * ss) {

                float fit = (rr.Width - 10 * ss - iconSpace) /
                            labelSize.Width;
                fUse = MakeFont(14 * k * fit, true);
                labelSize = Measure(g, label, fUse);
            }
            float groupW = iconSpace + labelSize.Width;
            float gx = rr.X + (rr.Width - groupW) / 2;
            if (id == BTN_MAIN) {
                float icx = gx + 7 * ss, icy = rr.Y + rr.Height / 2;
                SolidBrush iconBrush(fg);
                if (g_alarmRinging && g_mode == MODE_TIMER) {
                    g.FillRectangle(&iconBrush, icx - 5.5f * ss, icy - 5.5f * ss, 11 * ss, 11 * ss);
                } else if (g_mode == MODE_TIMER ? g_timerRunning
                           : g_mode == MODE_POMODORO ? g_pomoRunning : g_running) {
                    g.FillRectangle(&iconBrush, icx - 5 * ss, icy - 6 * ss, 3.6f * ss, 12 * ss);
                    g.FillRectangle(&iconBrush, icx + 1.4f * ss, icy - 6 * ss, 3.6f * ss, 12 * ss);
                } else {
                    PointF tri[3] = {PointF(icx - 4 * ss, icy - 6.5f * ss),
                                     PointF(icx - 4 * ss, icy + 6.5f * ss),
                                     PointF(icx + 7 * ss, icy)};
                    g.FillPolygon(&iconBrush, tri, 3);
                }
            }
            DrawTextIn(g, label, fUse, fg,
                       RectF(gx + iconSpace, rr.Y, labelSize.Width + 4, rr.Height),
                       StringAlignmentNear);

        };
        for (int pass = 0; pass < 2; ++pass) {
        hoverPass = pass == 1;
        if (g_mode == MODE_POMODORO) {
            drawButton(L.lapBtn, BTN_RESET, T(L"Reset", L"Zerar"), false);
            bool atStart = pomoLeft == PomoPhaseDurationMs();
            drawButton(L.mainBtn, BTN_MAIN,
                       g_pomoRunning ? T(L"Pause", L"Pausar")
                                     : atStart ? T(L"Start", L"Iniciar")
                                               : T(L"Resume", L"Continuar"), true);
            drawButton(L.restartBtn, BTN_RESTART, T(L"Restart", L"Reiniciar"), false);
            drawButton(L.skipBtn, BTN_SKIP, T(L"Skip", L"Pular"), false);
        } else if (g_mode == MODE_TIMER) {
            drawButton(L.lapBtn, BTN_RESET, T(L"Reset", L"Zerar"), false);
            std::wstring mainLabel = g_alarmRinging ? T(L"Stop alarm", L"Parar alarme")
                : g_timerRunning ? T(L"Pause", L"Pausar")
                : (g_timerFinished || timerLeft != g_timerDurationMs) ? T(L"Resume", L"Continuar")
                : T(L"Start", L"Iniciar");
            if (g_timerFinished && !g_alarmRinging) mainLabel = T(L"Again", L"De novo");
            drawButton(L.mainBtn, BTN_MAIN, mainLabel, true);
            drawButton(L.restartBtn, BTN_RESTART, T(L"Restart", L"Reiniciar"), false);
        } else {
            drawButton(L.lapBtn, BTN_LAP, T(L"Mark", L"Marcar"), false);
            drawButton(L.resetBtn, BTN_RESET, T(L"Reset", L"Zerar"), false);
            drawButton(L.mainBtn, BTN_MAIN,
                       g_running ? T(L"Pause", L"Pausar") : (elapsed > 0 ? T(L"Resume", L"Continuar") : T(L"Start", L"Iniciar")), true);
            drawButton(L.restartBtn, BTN_RESTART, T(L"Restart", L"Reiniciar"), false);
        }
        }

        auto drawLink = [&](const RectF& r0, int id, const std::wstring& label) {
            bool enabled = ButtonEnabled(id);
            bool hov = g_hoverBtn == id && enabled;
            RectF r = r0;
            if (g_pressedBtn == id && enabled) r.Y += 1 * s;
            Color fg = !enabled ? Color(90, pal.tertiary.GetR(), pal.tertiary.GetG(), pal.tertiary.GetB())
                                : (hov ? pal.text : pal.secondary);
            FillRound(g, r, r.Height / 2, hov ? pal.hoverBg : pal.surface);
            Color border = pal.border;
            if (!enabled) border = Color(120, border.GetR(), border.GetG(), border.GetB());
            StrokeRound(g, r, r.Height / 2, border);
            float lw = Measure(g, label, fSmall).Width;

            float stateW = id == BTN_ALARM_TOGGLE ? 18 * s : 0;
            float groupW = 15 * s + 6 * s + lw + stateW;
            float gx = r.X + (r.Width - groupW) / 2;
            float icx = gx + 7.5f * s, icy = r.Y + r.Height / 2;
            if (id == BTN_ALARM_TOGGLE) {
                DrawBellIcon(g, icx, icy, s, fg);
            } else {
                DrawSpeakerIcon(g, icx, icy, s, fg);
            }
            DrawTextIn(g, label, fSmall, fg,
                       RectF(gx + 21 * s, r.Y, lw + 4, r.Height),
                       StringAlignmentNear);
            if (id == BTN_ALARM_TOGGLE)
                DrawAlarmStateIcon(g, gx + 21 * s + lw + 12 * s, icy, s,
                                   pal);
        };
        if (g_mode == MODE_TIMER || g_mode == MODE_POMODORO) {
            drawLink(L.chipLink[0], BTN_ALARM_TOGGLE, T(L"Alarm", L"Alarme"));
            drawLink(L.chipLink[1], BTN_SOUND, T(L"Sound", L"Som"));
        }

        if (g_mode == MODE_POMODORO) {
            FillRound(g, L.lapsCard, 12 * s, pal.surface);
            StrokeRound(g, L.lapsCard, 12 * s, pal.border);
            int values[2] = {g_pomoFocusMin, g_pomoBreakMin};
            const wchar_t* labels[2] = {T(L"focus minutes", L"minutos de foco"),
                                        T(L"break minutes", L"minutos de pausa")};
            bool editable = !g_pomoRunning;
            for (int i = 0; i < 2; ++i) {
                RectF fr = L.pomoFieldRect[i];
                bool selected = editable && g_pomoSelectedField == i;
                FillRound(g, fr, 10 * s, selected ? pal.hoverBg : pal.bg);
                StrokeRound(g, fr, 10 * s, selected ? pal.text : pal.border,
                            selected ? 1.6f : 1.0f);
                wchar_t num[8];
                swprintf(num, 8, L"%02d", values[i]);
                Color fg = editable ? pal.text
                           : Color(120, pal.text.GetR(), pal.text.GetG(), pal.text.GetB());
                DrawTextIn(g, num, fField, fg, fr);
                DrawTextIn(g, labels[i], fSmall, pal.tertiary,
                           RectF(fr.X - 20 * s, fr.GetBottom() + 4 * s,
                                 fr.Width + 40 * s, 18 * s));
            }
            {
                bool hov = g_hoverBtn == BTN_POMO_INFO;
                RectF r = L.pomoInfoLink;
                FillRound(g, r, r.Height / 2,
                          hov ? pal.hoverBg : pal.surface);
                StrokeRound(g, r, r.Height / 2, pal.border);
                DrawTextIn(g, L"?", MakeFont(14, true),
                           hov ? pal.text : pal.secondary, r);
            }
        } else if (g_mode == MODE_TIMER) {
            FillRound(g, L.lapsCard, 12 * s, pal.surface);
            StrokeRound(g, L.lapsCard, 12 * s,
                        g_alarmRinging && g_flashPhase ? pal.red : pal.border,
                        g_alarmRinging && g_flashPhase ? 2.0f : 1.0f);
            long long dur = g_timerDurationMs;
            long long parts[3] = {dur / 3600000, (dur / 60000) % 60, (dur / 1000) % 60};
            const wchar_t* labels[3] = {T(L"hours", L"horas"), T(L"minutes", L"minutos"), T(L"seconds", L"segundos")};
            bool editable = !g_timerRunning && !g_alarmRinging;
            for (int i = 0; i < 3; ++i) {
                RectF fr = L.fieldRect[i];
                bool selected = editable && g_selectedField == i;
                FillRound(g, fr, 10 * s, selected ? pal.hoverBg : pal.bg);
                StrokeRound(g, fr, 10 * s, selected ? pal.text : pal.border,
                            selected ? 1.6f : 1.0f);
                wchar_t num[8];
                swprintf(num, 8, L"%02lld", parts[i]);
                Color fg = editable ? pal.text
                           : Color(120, pal.text.GetR(), pal.text.GetG(), pal.text.GetB());
                DrawTextIn(g, num, fField, fg, fr);
                DrawTextIn(g, labels[i], fSmall, pal.tertiary,
                           RectF(fr.X, fr.GetBottom() + 4 * s, fr.Width, 18 * s));
                if (i < 2) {
                    DrawTextIn(g, L":", fField, pal.tertiary,
                               RectF(fr.GetRight(), fr.Y, 18 * s, fr.Height));
                }
            }
        } else {
            FillRound(g, L.lapsCard, 12 * s, pal.surface);
            StrokeRound(g, L.lapsCard, 12 * s, pal.border);
            float headerH = MarkerHeaderH(s);
            std::wstring markersTitle = T(L"MARKERS", L"MARCADORES");
            float markersTitleW = Measure(g, markersTitle, fSmallSemi).Width;
            DrawTextIn(g, markersTitle, fSmallSemi, pal.secondary,
                       RectF(L.lapsCard.X + 16 * s, L.lapsCard.Y,
                             markersTitleW + 4, 40 * s),
                       StringAlignmentNear);
            if (!g_laps.empty()) {
                wchar_t count[16];
                swprintf(count, 16, L"%d", (int)g_laps.size());
                RectF pill(L.lapsCard.X + 24 * s + markersTitleW,
                           L.lapsCard.Y + 10 * s, 30 * s, 20 * s);
                FillRound(g, pill, 10 * s, pal.hoverBg);
                StrokeRound(g, pill, 10 * s, pal.border);
                DrawTextIn(g, count, fSmallSemi, pal.secondary, pill);
            }
            {
                bool clearEnabled = ButtonEnabled(BTN_CLEAR_LAPS);
                bool hov = clearEnabled && g_hoverBtn == BTN_CLEAR_LAPS;
                RectF r = L.clearLapsBtn;
                if (g_pressedBtn == BTN_CLEAR_LAPS && clearEnabled)
                    r.Y += 1 * s;
                if (hov) FillRound(g, r, 7 * s, pal.hoverBg);
                Color trash = pal.red;
                if (!hov)
                    trash = Color(clearEnabled ? 175 : 80, trash.GetR(),
                                  trash.GetG(), trash.GetB());
                DrawTrashIcon(g, r.X + r.Width / 2, r.Y + r.Height / 2, s,
                              trash);
            }
            Pen divPen(pal.border, 1.0f);
            g.DrawLine(&divPen, L.lapsCard.X + 1, L.lapsCard.Y + headerH,
                       L.lapsCard.GetRight() - 1, L.lapsCard.Y + headerH);

            float rowsTop = L.lapsCard.Y + headerH;
            float rowsH = L.lapsCard.Height - headerH;
            float rowH = MarkerRowH(s);
            if (g_laps.empty()) {
                DrawTextIn(g, T(L"No markers recorded yet.", L"Nenhum marcador registrado ainda."), fRow, pal.tertiary,
                           RectF(L.lapsCard.X, rowsTop, L.lapsCard.Width, rowsH));
            } else {
                float contentH = rowH * (float)g_laps.size();
                float maxScroll = std::max(0.0f, contentH - rowsH);
                g_scrollPx = std::max(0.0f, std::min(g_scrollPx, maxScroll));

                GraphicsState state = g.Save();
                RectF clip(L.lapsCard.X + 1, rowsTop, L.lapsCard.Width - 2, rowsH - 6 * s);
                g.SetClip(clip);

                for (int display = 0; display < (int)g_laps.size(); ++display) {
                    int i = (int)g_laps.size() - 1 - display;
                    float y = rowsTop + display * rowH - g_scrollPx;
                    if (y + rowH < rowsTop || y > rowsTop + rowsH) continue;
                    long long lapMs = g_laps[i] - (i ? g_laps[i - 1] : 0);
                    wchar_t num[16];
                    swprintf(num, 16, L"#%02d", i + 1);
                    DrawTextIn(g, num, fRow, pal.tertiary,
                               RectF(L.lapsCard.X + 16 * s, y, 52 * s, rowH),
                               StringAlignmentNear);

                    DrawTextIn(g, FormatFull(lapMs), fRowSemi, pal.text,
                               RectF(L.lapsCard.X + 70 * s, y, 130 * s, rowH),
                               StringAlignmentNear);

                    {
                        std::wstring sess = MarkerSessionLabel(i);
                        if (!sess.empty()) {
                            Font* fSess = MakeFont(13.5f, false, false,
                                                   false, true);
                            float totalW =
                                Measure(g, FormatFull(g_laps[i]), fRow)
                                    .Width;
                            float durW =
                                Measure(g, FormatFull(lapMs), fRowSemi)
                                    .Width;
                            float barX = L.lapsCard.X + 70 * s + durW +
                                         11 * s;
                            float sessX = barX + 12 * s;
                            float sessRight = L.lapsCard.GetRight() -
                                              54 * s - totalW - 18 * s;
                            float sessW = sessRight - sessX;
                            if (sessW > 24 * s) {

                                Color barCol(150, pal.tertiary.GetR(),
                                             pal.tertiary.GetG(),
                                             pal.tertiary.GetB());
                                Pen barPen(barCol, 1.0f);
                                float barH = 15 * s;
                                float barY = y + (rowH - barH) / 2;
                                g.DrawLine(&barPen, barX, barY, barX,
                                           barY + barH);
                                DrawTextIn(g, sess, fSess, pal.secondary,
                                           RectF(sessX, y, sessW, rowH),
                                           StringAlignmentNear,
                                           StringAlignmentCenter, true);
                            }
                        }
                    }
                    DrawTextIn(g, FormatFull(g_laps[i]), fRow, pal.secondary,
                               RectF(L.lapsCard.GetRight() - 164 * s, y,
                                     110 * s, rowH),
                               StringAlignmentFar);

                    {
                        RectF cr = MarkerCopyRect(L, y);
                        bool hov = g_hoverBtn == BTN_MARKER_COPY &&
                                   g_markerCopyHover == i;
                        bool copied = g_markerCopiedIdx == i &&
                                      EpochMs() < g_markerCopiedUntilMs;
                        if (g_pressedBtn == BTN_MARKER_COPY &&
                            g_markerCopyPressed == i)
                            cr.Y += 1 * s;
                        if (hov) FillRound(g, cr, 7 * s, pal.hoverBg);
                        float ccx = cr.X + cr.Width / 2;
                        float ccy = cr.Y + cr.Height / 2;
                        if (copied)
                            DrawCheckIcon(g, ccx, ccy, s, pal.green);
                        else
                            DrawCopyIcon(g, ccx, ccy, s,
                                         hov ? pal.text : pal.tertiary);
                    }
                    if (display < (int)g_laps.size() - 1) {
                        g.DrawLine(&divPen, L.lapsCard.X + 16 * s, y + rowH,
                                   L.lapsCard.GetRight() - 16 * s, y + rowH);
                    }
                }
                g.Restore(state);

                if (maxScroll > 0) {
                    float trackH = rowsH - 12 * s;
                    float thumbH = std::max(28 * s, trackH * rowsH / contentH);
                    float thumbY = rowsTop + 6 * s + (trackH - thumbH) * (g_scrollPx / maxScroll);
                    FillRound(g, RectF(L.lapsCard.GetRight() - 7 * s, thumbY, 3.5f * s, thumbH),
                              1.75f * s, pal.border);
                }
            }
        }

        {
            bool hov = g_hoverBtn == BTN_GITHUB;
            DrawTextIn(g, L"@Felpscripter", fSmallSemi, hov ? pal.text : pal.secondary,
                       L.githubLink, StringAlignmentFar);
            if (hov) {
                SizeF sz = Measure(g, L"@Felpscripter", fSmallSemi);
                Pen pen(pal.text, 1.0f);
                float y = L.githubLink.Y + L.githubLink.Height / 2 + 9 * s;
                g.DrawLine(&pen, L.githubLink.GetRight() - sz.Width, y,
                           L.githubLink.GetRight(), y);
            }
        }

        if (g_helpOpen) {
            SolidBrush dim(Color(165, 0, 0, 0));
            g.FillRectangle(&dim, 0, 0, w, h);
            FillRound(g, L.helpCard, 16 * s, pal.surface);
            StrokeRound(g, L.helpCard, 16 * s, pal.border);
            float hs = std::min(s, g_baseScale * 1.25f);
            float k = hs / s;
            float pad = 34 * hs;
            float hx = L.helpCard.X + pad;
            float hw = L.helpCard.Width - pad * 2;
            float y = L.helpCard.Y + 22 * hs;
            DrawTextIn(g, T(L"Help", L"Ajuda"), MakeFont(21 * k, true, true),
                       pal.text, RectF(hx, y, 220 * hs, 34 * hs),
                       StringAlignmentNear);
            DrawTextIn(g, T(L"Keyboard shortcuts and where things live",
                            L"Atalhos do teclado e onde fica cada coisa"),
                       MakeFont(12.5f * k, false), pal.secondary,
                       RectF(hx, y + 36 * hs, hw - 50 * hs, 22 * hs),
                       StringAlignmentNear);
            {
                bool hov = g_hoverBtn == BTN_HELP_CLOSE;
                if (hov) FillRound(g, L.helpCloseBtn, 7 * s, pal.hoverBg);
                float cx = L.helpCloseBtn.X + L.helpCloseBtn.Width / 2;
                float cy = L.helpCloseBtn.Y + L.helpCloseBtn.Height / 2;
                Pen pen(pal.secondary, 1.6f * s);
                pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
                g.DrawLine(&pen, cx - 5 * s, cy - 5 * s, cx + 5 * s, cy + 5 * s);
                g.DrawLine(&pen, cx + 5 * s, cy - 5 * s, cx - 5 * s, cy + 5 * s);
            }
            float top = y + 74 * hs;
            {
                Pen pen(pal.border, 1.0f);
                g.DrawLine(&pen, hx, top - 12 * hs, hx + hw, top - 12 * hs);
            }
            struct HelpRow { const wchar_t* key; const wchar_t* action; };
            struct HelpSection { const wchar_t* title; HelpRow rows[7]; int count; };
            const HelpSection sections[5] = {
                {T(L"STOPWATCH", L"CRONÔMETRO"), {
                    {T(L"Space", L"Espaço"), T(L"Start / pause", L"Iniciar / pausar")},
                    {L"L", T(L"Mark a marker", L"Marcar marcador")},
                    {L"R", T(L"Restart", L"Reiniciar")},
                    {T(L"Delete", L"Delete"), T(L"Reset", L"Zerar")},
                    {L"Ctrl + C", T(L"Copy the time", L"Copiar o tempo")},
                }, 5},
                {T(L"TIMER", L"TEMPORIZADOR"), {
                    {T(L"Space / Enter", L"Espaço / Enter"), T(L"Start / pause / stop the alarm", L"Iniciar / pausar / parar o alarme")},
                    {L"0–9", T(L"Type the duration in the fields", L"Digitar a duração nos campos")},
                    {L"Tab / ← →", T(L"Switch field", L"Trocar de campo")},
                    {T(L"↑ ↓ / wheel", L"↑ ↓ / roda"), T(L"Adjust the selected field", L"Ajustar o campo selecionado")},
                    {L"R", T(L"Restart the countdown", L"Reiniciar a contagem")},
                    {T(L"Delete", L"Delete"), T(L"Reset", L"Zerar")},
                    {T(L"Alarm / Sound", L"Alarme / Som"), T(L"Toggle the alarm, pick its sound", L"Ligar o alarme, escolher o som")},
                }, 7},
                {L"POMODORO", {
                    {T(L"Space / Enter", L"Espaço / Enter"), T(L"Start / pause", L"Iniciar / pausar")},
                    {L"N", T(L"Skip to the next phase", L"Pular para a próxima fase")},
                    {L"0–9", T(L"Type focus / break minutes", L"Digitar minutos de foco / pausa")},
                    {L"R", T(L"Restart the phase", L"Reiniciar a fase")},
                    {L"Delete", T(L"Reset the cycle", L"Zerar o ciclo")},
                }, 5},
                {T(L"SESSIONS", L"SESSÕES"), {
                    {T(L"Session pill", L"Botão de sessão"), T(L"Pick a session above the modes", L"Escolha a sessão acima dos modos")},
                    {T(L"Free", L"Livre"), T(L"Counts nothing at all", L"Não conta nada")},
                    {T(L"Ranking (trophy)", L"Ranking (troféu)"), T(L"Total, today, starts, Export", L"Total, hoje, inícios, Exportar")},
                    {T(L"Starts", L"Inícios"), T(L"Each Start counts; time is kept", L"Cada início conta; o tempo fica")},
                }, 4},
                {T(L"GENERAL", L"GERAL"), {
                    {L"T", T(L"Light / dark theme", L"Tema claro / escuro")},
                    {L"M", T(L"Mini mode (always on top)", L"Modo mini (sempre no topo)")},
                    {L"F11", T(L"Fullscreen", L"Tela cheia")},
                    {L"Esc", T(L"Exit fullscreen / close help", L"Sair da tela cheia / fechar a ajuda")},
                    {T(L"Double click", L"Duplo clique"), T(L"Fullscreen (clock or bar)", L"Tela cheia (relógio ou barra)")},
                }, 5},
            };
            const float rowH = 30 * hs, headH = 36 * hs, secGap = 20 * hs;
            auto secH = [&](const HelpSection& sec) {
                return headH + sec.count * rowH;
            };
            bool twoCol = hw >= 640 * hs;
            float gap = 44 * hs;
            float colW = twoCol ? (hw - gap) / 2 : hw;
            float contentH;
            if (twoCol) {
                float left = secH(sections[0]) + secGap + secH(sections[1]);
                float right = secH(sections[2]) + secGap + secH(sections[3]) +
                              secGap + secH(sections[4]);
                contentH = std::max(left, right);
            } else {
                contentH = 0;
                for (const HelpSection& sec : sections)
                    contentH += secH(sec) + secGap;
                contentH -= secGap;
            }
            float viewH = L.helpCard.GetBottom() - 22 * hs - top;
            float maxScroll = std::max(0.0f, contentH - viewH);
            g_helpScroll = std::min(g_helpScroll, maxScroll);
            GraphicsState clipState = g.Save();
            g.SetClip(RectF(L.helpCard.X + 4 * hs, top - 6 * hs,
                            L.helpCard.Width - 8 * hs, viewH + 12 * hs));
            Font* fKey = MakeFont(12.5f * k, true);
            Font* fAct = MakeFont(13 * k, false);
            auto drawSection = [&](const HelpSection& sec, float cx, float cy) {
                FillRound(g, RectF(cx, cy + 3 * hs, 4 * hs, 16 * hs),
                          2 * hs, pal.green);
                DrawTextIn(g, sec.title, MakeFont(13.5f * k, true, true),
                           pal.green,
                           RectF(cx + 13 * hs, cy, colW - 13 * hs, 24 * hs),
                           StringAlignmentNear);
                cy += headH;
                float keyColW = std::min(140 * hs, colW * 0.37f);
                for (int i = 0; i < sec.count; ++i) {
                    float kw = std::min(keyColW - 10 * hs,
                        std::max(36 * hs,
                                 Measure(g, sec.rows[i].key, fKey).Width +
                                     22 * hs));
                    RectF chip(cx, cy + 3 * hs, kw, 25 * hs);
                    FillRound(g, chip, 6 * hs, pal.hoverBg);
                    StrokeRound(g, chip, 6 * hs, pal.border);
                    DrawTextIn(g, sec.rows[i].key, fKey, pal.text, chip);
                    DrawTextIn(g, sec.rows[i].action, fAct, pal.secondary,
                               RectF(cx + keyColW, cy, colW - keyColW,
                                     rowH),
                               StringAlignmentNear);
                    cy += rowH;
                }
                return cy;
            };
            float startY = top - g_helpScroll;
            if (twoCol) {
                float ly = drawSection(sections[0], hx, startY);
                drawSection(sections[1], hx, ly + secGap);
                float rx = hx + colW + gap;
                float ry = drawSection(sections[2], rx, startY);
                ry = drawSection(sections[3], rx, ry + secGap);
                drawSection(sections[4], rx, ry + secGap);
                Pen pen(pal.border, 1.0f);
                float midX = hx + colW + gap / 2;
                g.DrawLine(&pen, midX, startY + 2 * hs, midX,
                           startY + contentH - 4 * hs);
            } else {
                float cy = startY;
                for (const HelpSection& sec : sections)
                    cy = drawSection(sec, hx, cy) + secGap;
            }
            g.Restore(clipState);
            if (maxScroll > 0) {
                float trackH = viewH - 8 * hs;
                float thumbH = std::max(36 * hs,
                                        trackH * viewH / contentH);
                float thumbY = top + 4 * hs +
                    (trackH - thumbH) * (g_helpScroll / maxScroll);
                FillRound(g, RectF(L.helpCard.GetRight() - 12 * hs, thumbY,
                                   4 * hs, thumbH),
                          2 * hs, pal.tertiary);
            }
        }

        if (g_pomoInfoOpen) {
            float hs = std::min(s, g_baseScale * 1.25f);
            float k = hs / s;
            SolidBrush dim(Color(165, 0, 0, 0));
            g.FillRectangle(&dim, 0, 0, w, h);
            FillRound(g, L.pomoInfoCard, 16 * hs, pal.surface);
            StrokeRound(g, L.pomoInfoCard, 16 * hs, pal.border);
            float pad = 34 * hs;
            float hx = L.pomoInfoCard.X + pad;
            float hw = L.pomoInfoCard.Width - pad * 2;
            float y = L.pomoInfoCard.Y + 22 * hs;
            DrawTextIn(g, T(L"What is Pomodoro?", L"O que é Pomodoro?"),
                       MakeFont(21 * k, true, true),
                       pal.text, RectF(hx, y, hw - 50 * hs, 34 * hs),
                       StringAlignmentNear);
            {
                bool hov = g_hoverBtn == BTN_POMO_INFO_CLOSE;
                if (hov) FillRound(g, L.pomoInfoCloseBtn, 7 * hs, pal.hoverBg);
                float cx = L.pomoInfoCloseBtn.X + L.pomoInfoCloseBtn.Width / 2;
                float cy = L.pomoInfoCloseBtn.Y + L.pomoInfoCloseBtn.Height / 2;
                Pen pen(pal.secondary, 1.6f * hs);
                pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
                g.DrawLine(&pen, cx - 5 * hs, cy - 5 * hs, cx + 5 * hs, cy + 5 * hs);
                g.DrawLine(&pen, cx + 5 * hs, cy - 5 * hs, cx - 5 * hs, cy + 5 * hs);
            }
            {
                Pen pen(pal.border, 1.0f);
                g.DrawLine(&pen, hx, L.pomoInfoCard.Y + 70 * hs,
                           hx + hw, L.pomoInfoCard.Y + 70 * hs);
            }
            float contentH = PomoInfoContentH(L.pomoInfoCard.Width, s);
            float maxScroll = std::max(0.0f,
                                       contentH - L.pomoInfoCard.Height);
            g_pomoInfoScroll = std::clamp(g_pomoInfoScroll, 0.0f, maxScroll);
            y = L.pomoInfoCard.Y + 86 * hs - g_pomoInfoScroll;
            GraphicsState clipState = g.Save();
            g.SetClip(RectF(L.pomoInfoCard.X + 4 * hs,
                            L.pomoInfoCard.Y + 78 * hs,
                            L.pomoInfoCard.Width - 8 * hs,
                            L.pomoInfoCard.Height - 90 * hs));
            Font* fBody = MakeFont(13.5f * k, false);
            for (const auto& item : PomoInfoItems()) {
                if (item.first == 1) {
                    y += 12 * hs;
                    FillRound(g, RectF(hx, y + 3 * hs, 4 * hs, 16 * hs),
                              2 * hs, pal.green);
                    DrawTextIn(g, item.second, MakeFont(13.5f * k, true, true),
                               pal.green,
                               RectF(hx + 13 * hs, y, hw - 13 * hs, 24 * hs),
                               StringAlignmentNear);
                    y += 36 * hs;
                    continue;
                }
                SolidBrush dotBrush(pal.green);
                float dotR = 2.2f * hs;
                g.FillEllipse(&dotBrush, hx + 3 * hs - dotR,
                              y + 8 * hs - dotR, dotR * 2, dotR * 2);
                float textW = hw - 18 * hs;
                float textH = MeasureWrappedHeight(g, item.second, fBody,
                                                   textW);
                DrawTextIn(g, item.second, fBody, pal.secondary,
                           RectF(hx + 18 * hs, y, textW, textH + 4 * hs),
                           StringAlignmentNear, StringAlignmentNear);
                y += textH + 14 * hs;
            }
            g.Restore(clipState);
            DrawInfoScrollbar(g, L.pomoInfoCard, s, pal, contentH,
                              g_pomoInfoScroll);
        }

        if (g_soundOpen) {
            float ms = SessModalScale(s), ratio = ms / s;
            Font* fTitleM = MakeFont(16 * ratio, true, true);
            Font* fRowM = MakeFont(13.5f * ratio, false);
            Font* fRowSemiM = MakeFont(13.5f * ratio, true);
            Font* fSmallM = MakeFont(11 * ratio, false);
            SolidBrush dim(Color(165, 0, 0, 0));
            g.FillRectangle(&dim, 0, 0, w, h);
            RectF card = L.soundCard;
            FillRound(g, card, 16 * ms, pal.surface);
            StrokeRound(g, card, 16 * ms, pal.border);
            float hx = card.X + 18 * ms;
            DrawTextIn(g, T(L"Alarm sound", L"Som do alarme"), fTitleM,
                       pal.text,
                       RectF(hx, card.Y + 10 * ms, card.Width - 76 * ms,
                             28 * ms),
                       StringAlignmentNear);
            {
                bool hov = g_hoverBtn == BTN_SOUND_CLOSE;
                if (hov) FillRound(g, L.soundCloseBtn, 7 * ms, pal.hoverBg);
                float cx = L.soundCloseBtn.X + L.soundCloseBtn.Width / 2;
                float cy = L.soundCloseBtn.Y + L.soundCloseBtn.Height / 2;
                Pen pen(pal.secondary, 1.6f * ms);
                StyleIconPen(pen);
                g.DrawLine(&pen, cx - 5 * ms, cy - 5 * ms, cx + 5 * ms,
                           cy + 5 * ms);
                g.DrawLine(&pen, cx + 5 * ms, cy - 5 * ms, cx - 5 * ms,
                           cy + 5 * ms);
            }

            {
                RectF r = L.soundAlarmBtn;
                bool hov = g_hoverBtn == BTN_ALARM_TOGGLE;
                FillRound(g, r, 10 * ms, hov ? pal.hoverBg : pal.bg);
                StrokeRound(g, r, 10 * ms, pal.border);
                float cy = r.Y + r.Height / 2;
                DrawBellIcon(g, r.X + 22 * ms, cy, ms,
                             hov ? pal.text : pal.secondary);
                DrawTextIn(g, T(L"Alarm", L"Alarme"), fRowSemiM, pal.text,
                           RectF(r.X + 40 * ms, r.Y, r.Width - 84 * ms,
                                 r.Height),
                           StringAlignmentNear);
                DrawAlarmStateIcon(g, r.GetRight() - 24 * ms, cy, ms, pal);
            }
            const wchar_t* names[5] = {
                T(L"Classic", L"Clássico"), T(L"Dawn", L"Amanhecer"),
                T(L"Playful", L"Divertido"), T(L"Calm", L"Calmo"),
                T(L"Custom sound", L"Som personalizado")};
            for (int i = 0; i < 5; ++i) {
                RectF r = L.soundRow[i];
                bool selected = g_alarmSound == i;
                bool hov = g_hoverBtn == BTN_SOUND_ROW0 + i;
                if (selected || hov) FillRound(g, r, 10 * ms, pal.hoverBg);
                if (selected) StrokeRound(g, r, 10 * ms, pal.border);
                float cy = r.Y + r.Height / 2;
                float radioCx = r.X + 20 * ms;
                Pen radioPen(selected ? pal.text : pal.tertiary,
                             1.6f * ms);
                g.DrawEllipse(&radioPen, radioCx - 8 * ms, cy - 8 * ms,
                              16 * ms, 16 * ms);
                if (selected) {
                    SolidBrush dot(pal.green);
                    g.FillEllipse(&dot, radioCx - 4 * ms, cy - 4 * ms,
                                  8 * ms, 8 * ms);
                }
                float textX = r.X + 40 * ms;
                float textRight = (i == 4 ? L.soundChooseBtn.X
                                          : L.soundPlay[i].X) - 8 * ms;
                if (i == 4) {
                    DrawTextIn(g, names[i], fRowSemiM, pal.text,
                               RectF(textX, r.Y + 7 * ms,
                                     textRight - textX, 22 * ms),
                               StringAlignmentNear);
                    std::wstring file = g_alarmCustomFile.empty()
                        ? T(L"No file chosen yet",
                            L"Nenhum arquivo escolhido ainda")
                        : g_alarmCustomFile;
                    DrawTextIn(g, file, fSmallM, pal.tertiary,
                               RectF(textX, r.Y + 30 * ms,
                                     textRight - textX, 18 * ms),
                               StringAlignmentNear);
                } else {
                    DrawTextIn(g, names[i],
                               selected ? fRowSemiM : fRowM, pal.text,
                               RectF(textX, r.Y, textRight - textX,
                                     r.Height),
                               StringAlignmentNear);
                }
                if (i == 4) {
                    RectF cr = L.soundChooseBtn;
                    bool chov = g_hoverBtn == BTN_SOUND_CHOOSE;
                    if (g_pressedBtn == BTN_SOUND_CHOOSE) cr.Y += 1 * ms;
                    FillRound(g, cr, cr.Height / 2,
                              chov ? pal.hoverBg : pal.bg);
                    StrokeRound(g, cr, cr.Height / 2, pal.border);
                    DrawTextIn(g, T(L"Choose", L"Escolher"), fSmallM,
                               chov ? pal.text : pal.secondary, cr);
                }
                RectF pr = L.soundPlay[i];
                bool phov = g_hoverBtn == BTN_SOUND_PLAY0 + i;
                if (g_pressedBtn == BTN_SOUND_PLAY0 + i) pr.Y += 1 * ms;
                FillRound(g, pr, pr.Height / 2,
                          phov ? pal.hoverBg : pal.bg);
                StrokeRound(g, pr, pr.Height / 2, pal.border);
                DrawPlayIcon(g, pr.X + pr.Width / 2 + 1 * ms,
                             pr.Y + pr.Height / 2, ms,
                             phov ? pal.text : pal.secondary);
            }
            if (SoundNoteVisible()) {
                std::wstring note = AlarmCustomExists()
                    ? T(L"Couldn't play that file — Classic will play.",
                        L"Não consegui tocar esse arquivo — o Clássico "
                        L"vai tocar.")
                    : T(L"Custom file not found — Classic will play.",
                        L"Arquivo personalizado não encontrado — o "
                        L"Clássico vai tocar.");
                DrawTextIn(g, note, fSmallM, pal.secondary,
                           RectF(hx, L.soundRow[4].GetBottom() + 4 * ms,
                                 card.Width - 36 * ms, 20 * ms),
                           StringAlignmentNear);
            }
        }

        if (g_sessUi != SESS_NONE)
            PaintSessionUi(g, L, pal, s, (float)w, (float)h, fBtn, fSmall,
                           fRow, fRowSemi);

        if (g_sessUi == SESS_NONE && !g_helpOpen && !g_pomoInfoOpen &&
            !g_soundOpen)
            DrawLangMenu(g, L, s, pal);

        if (g_alarmRinging && g_flashPhase) {
            Pen flashPen(pal.red, 3.0f);
            g.DrawRectangle(&flashPen, 1.5f, 1.5f, w - 3.0f, h - 3.0f);
        }

    }

    if (g_transFromMode >= 0 && !g_transNewReady && g_transOldBmp &&
        g_transOldW == w && g_transOldH == h) {
        CaptureFrame(g_transNewBmp, g_transNewDC, w, h);
        g_transNewReady = true;
        ComposeTransitionFrame(w, h);
    }

    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);

    BitBlt(dc, ps.rcPaint.left, ps.rcPaint.top,
           ps.rcPaint.right - ps.rcPaint.left,
           ps.rcPaint.bottom - ps.rcPaint.top,
           g_memDC, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY);
    EndPaint(hwnd, &ps);
}

static std::vector<short> BuildAlarmMelody(int soundId) {
    struct Note { double freq; double seconds; };
    struct Melody {
        Note notes[8];
        int count;
        double gap, decay, harm2, harm3, amp, attack;
    };
    static const Melody kMelodies[4] = {

        {{{659.25, 0.16}, {783.99, 0.16}, {987.77, 0.34}, {880.00, 0.16},
          {783.99, 0.16}, {659.25, 0.46}, {587.33, 0.16}, {659.25, 0.72}},
         8, 0.045, 3.2, 0.45, 0.18, 0.52, 0.008},

        {{{523.25, 0.18}, {659.25, 0.18}, {783.99, 0.18}, {1046.50, 0.50},
          {783.99, 0.18}, {659.25, 0.18}, {1046.50, 0.65}, {0, 0}},
         7, 0.045, 1.8, 0.25, 0.06, 0.48, 0.020},

        {{{440.00, 0.12}, {523.25, 0.12}, {659.25, 0.12}, {880.00, 0.20},
          {783.99, 0.12}, {659.25, 0.12}, {587.33, 0.12}, {659.25, 0.38}},
         8, 0.030, 5.5, 0.30, 0.10, 0.55, 0.004},

        {{{329.63, 0.40}, {493.88, 0.40}, {659.25, 0.60}, {587.33, 0.40},
          {493.88, 0.85}, {0, 0}, {0, 0}, {0, 0}},
         5, 0.060, 2.0, 0.35, 0.08, 0.50, 0.015},
    };
    const Melody& melody = kMelodies[std::max(0, std::min(3, soundId))];
    const int sampleRate = 44100;
    std::vector<short> samples;
    for (int n = 0; n < melody.count; ++n) {
        const Note& note = melody.notes[n];
        int count = (int)(note.seconds * sampleRate);
        for (int i = 0; i < count; ++i) {
            double t = (double)i / sampleRate;
            double attack = std::min(1.0, t / melody.attack);
            double envelope = attack * exp(-melody.decay * t / note.seconds);
            double wave = sin(2 * 3.14159265358979 * note.freq * t)
                        + melody.harm2 *
                              sin(4 * 3.14159265358979 * note.freq * t)
                        + melody.harm3 *
                              sin(6 * 3.14159265358979 * note.freq * t);
            double value = melody.amp * envelope * wave /
                           (1.0 + melody.harm2 + melody.harm3);
            samples.push_back((short)(value * 32767));
        }
        int gapCount = (int)(melody.gap * sampleRate);
        samples.insert(samples.end(), gapCount, 0);
    }
    return samples;
}
static bool AlarmShouldStop(int gen) {
    return g_alarmStop.load() || gen != g_alarmGen.load();
}
static void AlarmSleep(int ms, int gen) {
    for (int done = 0; done < ms && !AlarmShouldStop(gen); done += 50)
        Sleep(50);
}
static void PlayBuiltInAlarm(int soundId, int repeats, int gen) {
    std::vector<short> samples = BuildAlarmMelody(soundId);
    WAVEFORMATEX fmt = {};
    fmt.wFormatTag = WAVE_FORMAT_PCM;
    fmt.nChannels = 1;
    fmt.nSamplesPerSec = 44100;
    fmt.wBitsPerSample = 16;
    fmt.nBlockAlign = 2;
    fmt.nAvgBytesPerSec = 44100 * 2;
    HWAVEOUT waveOut = nullptr;
    if (waveOutOpen(&waveOut, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) !=
        MMSYSERR_NOERROR)
        return;
    long long startedAt = EpochMs();
    int left = repeats;
    while (!AlarmShouldStop(gen)) {
        WAVEHDR header = {};
        header.lpData = (LPSTR)samples.data();
        header.dwBufferLength = (DWORD)(samples.size() * sizeof(short));
        if (waveOutPrepareHeader(waveOut, &header, sizeof(header)) !=
            MMSYSERR_NOERROR)
            break;
        waveOutWrite(waveOut, &header, sizeof(header));
        while (!(header.dwFlags & WHDR_DONE) && !AlarmShouldStop(gen))
            Sleep(40);
        if (AlarmShouldStop(gen)) waveOutReset(waveOut);
        waveOutUnprepareHeader(waveOut, &header, sizeof(header));
        if (left > 0 && --left <= 0) break;
        if (left < 0 && EpochMs() - startedAt > 5LL * 60 * 1000) break;
        AlarmSleep(600, gen);
    }
    waveOutClose(waveOut);
}
static bool Mci(const std::wstring& cmd) {
    return mciSendStringW(cmd.c_str(), nullptr, 0, nullptr) == 0;
}
static std::wstring MciStatus(const std::wstring& alias,
                              const wchar_t* what) {
    wchar_t buf[128] = {0};
    std::wstring cmd = L"status " + alias + L" " + what;
    if (mciSendStringW(cmd.c_str(), buf, 128, nullptr) != 0) return L"";
    return buf;
}

static bool PlayCustomAlarm(const std::wstring& path, int repeats,
                            int gen) {
    std::wstring alias = L"StudyTimerAlarm" + std::to_wstring(gen);

    if (!Mci(L"open \"" + path + L"\" alias " + alias)) return false;
    bool ok = true;
    Mci(L"set " + alias + L" time format milliseconds");
    long long lengthMs = 0;
    std::wstring lenText = MciStatus(alias, L"length");
    if (!lenText.empty()) {
        try { lengthMs = std::stoll(lenText); } catch (...) { lengthMs = 0; }
    }
    if (repeats < 0) {
        long long startedAt = EpochMs();
        long long lastPlayAt = startedAt;
        bool repeatOk = Mci(L"play " + alias + L" repeat");
        while (repeatOk && !AlarmShouldStop(gen) &&
               EpochMs() - startedAt <= 5LL * 60 * 1000) {

            if (EpochMs() - lastPlayAt > 300 &&
                MciStatus(alias, L"mode") == L"stopped") {
                AlarmSleep(600, gen);
                if (AlarmShouldStop(gen)) break;
                lastPlayAt = EpochMs();
                repeatOk = Mci(L"play " + alias + L" repeat");
            }
            Sleep(50);
        }
        if (!repeatOk && !AlarmShouldStop(gen) &&
            EpochMs() - startedAt <= 5LL * 60 * 1000) {

            ok = false;
            while (!AlarmShouldStop(gen) &&
                   EpochMs() - startedAt <= 5LL * 60 * 1000) {
                if (!Mci(L"play " + alias + L" from 0")) break;
                ok = true;
                long long playAt = EpochMs();
                while (!AlarmShouldStop(gen)) {
                    std::wstring mode = MciStatus(alias, L"mode");
                    if (mode == L"stopped" &&
                        EpochMs() - playAt > 250)
                        break;
                    if (mode.empty() && lengthMs == 0 &&
                        EpochMs() - playAt > 1000)
                        break;
                    if (lengthMs > 0 &&
                        EpochMs() - playAt > lengthMs + 2000)
                        break;
                    Sleep(50);
                }
                AlarmSleep(600, gen);
            }
        }
    } else {
        for (int rep = 0; rep < repeats && ok; ++rep) {
            if (AlarmShouldStop(gen)) break;
            if (!Mci(L"play " + alias + L" from 0")) { ok = false; break; }
            long long startedAt = EpochMs();
            while (!AlarmShouldStop(gen)) {
                std::wstring mode = MciStatus(alias, L"mode");
                if (mode == L"stopped" &&
                    EpochMs() - startedAt > 250)
                    break;
                if (mode.empty() && lengthMs == 0 && rep == 0 &&
                    EpochMs() - startedAt > 1000) {
                    ok = false;
                    break;
                }
                if (lengthMs > 0 &&
                    EpochMs() - startedAt > lengthMs + 2000)
                    break;
                Sleep(50);
            }
            if (rep + 1 < repeats) AlarmSleep(600, gen);
        }
    }
    Mci(L"stop " + alias);
    Mci(L"close " + alias);
    return ok;
}
static void AlarmThreadMain(int repeats, int soundId, int gen,
                            std::wstring customPath) {
    if (soundId == 4) {
        DWORD attrs = customPath.empty()
                          ? INVALID_FILE_ATTRIBUTES
                          : GetFileAttributesW(customPath.c_str());
        bool played = attrs != INVALID_FILE_ATTRIBUTES &&
                      !(attrs & FILE_ATTRIBUTE_DIRECTORY) &&
                      PlayCustomAlarm(customPath, repeats, gen);
        if (played) {
            g_alarmCustomInvalid = false;
        } else if (!AlarmShouldStop(gen)) {

            g_alarmCustomInvalid = true;
            if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
            PlayBuiltInAlarm(0, repeats, gen);
        }
    } else {
        PlayBuiltInAlarm(soundId, repeats, gen);
    }
    if (gen == g_alarmGen.load()) {
        g_alarmPlaying = false;
        g_alarmPreview = false;
    }
}
static void StartAlarmSoundFor(int soundId, int repeats, bool preview) {

    int gen = ++g_alarmGen;
    g_alarmStop = false;
    g_alarmPlaying = true;
    g_alarmPreview = preview;
    std::wstring customPath = soundId == 4 ? AlarmCustomPath() : L"";
    std::thread(AlarmThreadMain, repeats, soundId, gen, customPath)
        .detach();
}
static void StartAlarmSound(bool loop) {
    StartAlarmSoundFor(g_alarmSound, loop ? -1 : 1, false);
}
static void StartAlarmSoundTimes(int times) {
    StartAlarmSoundFor(g_alarmSound, times, false);
}
static void TestAlarmSound(int soundId) {

    if (g_alarmRinging) StartAlarmSoundFor(soundId, -1, false);
    else StartAlarmSoundFor(soundId, 1, true);
}
static void StopAlarmSound() {
    g_alarmStop = true;
    g_alarmPreview = false;
}
static void CloseSoundPicker() {
    if (g_alarmPreview.load()) StopAlarmSound();
    g_soundOpen = false;
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}
static void SelectAlarmSound(int soundId, bool play) {
    if (!play && soundId != g_alarmSound && g_alarmPreview.load())
        StopAlarmSound();
    g_alarmSound = soundId;
    SaveState();
    if (play) TestAlarmSound(soundId);
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}
static void ChooseCustomAlarmFile() {
    wchar_t file[4096] = {0};
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    static const wchar_t* const kAudioFilter[UI_LANG_COUNT] = {
        L"Audio files\0*.wav;*.mp3;*.ogg;*.wma;*.m4a\0"
        L"All files\0*.*\0",
        L"Arquivos de \u00e1udio\0*.wav;*.mp3;*.ogg;*.wma;*.m4a\0"
        L"Todos os arquivos\0*.*\0",
        L"Archivos de audio\0*.wav;*.mp3;*.ogg;*.wma;*.m4a\0"
        L"Todos los archivos\0*.*\0",
        L"Fichiers audio\0*.wav;*.mp3;*.ogg;*.wma;*.m4a\0"
        L"Tous les fichiers\0*.*\0",
        L"Audiodateien\0*.wav;*.mp3;*.ogg;*.wma;*.m4a\0"
        L"Alle Dateien\0*.*\0",
        L"File audio\0*.wav;*.mp3;*.ogg;*.wma;*.m4a\0"
        L"Tutti i file\0*.*\0",
    };
    ofn.lpstrFilter = kAudioFilter[LangIdx()];
    ofn.lpstrFile = file;
    ofn.nMaxFile = 4096;
    ofn.lpstrTitle = T(L"Choose alarm sound", L"Escolher som do alarme");
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&ofn)) return;
    std::wstring src = file;
    size_t slash = src.find_last_of(L"\\/");
    std::wstring base = slash == std::wstring::npos
                            ? src : src.substr(slash + 1);
    std::wstring ext = AlarmCustomExt(base);
    bool wasRinging = g_alarmRinging;
    StopAlarmSound();
    Sleep(150);
    bool copied = false;
    if (!ext.empty()) {
        std::wstring dir = StateDir();
        std::wstring tmp = dir + L"\\custom-alarm.tmp." + ext;
        std::wstring dst = dir + L"\\custom-alarm." + ext;
        WIN32_FILE_ATTRIBUTE_DATA info = {};
        if (CopyFileW(src.c_str(), tmp.c_str(), FALSE) &&
            GetFileAttributesExW(tmp.c_str(), GetFileExInfoStandard,
                                 &info) &&
            (info.nFileSizeHigh > 0 || info.nFileSizeLow > 0) &&
            MoveFileExW(tmp.c_str(), dst.c_str(),
                        MOVEFILE_REPLACE_EXISTING |
                            MOVEFILE_WRITE_THROUGH)) {
            copied = true;

            const wchar_t* exts[5] = {L"wav", L"mp3", L"ogg", L"wma",
                                      L"m4a"};
            for (const wchar_t* other : exts)
                if (ext != other)
                    DeleteFileW((dir + L"\\custom-alarm." + other).c_str());
        } else {
            DeleteFileW(tmp.c_str());
        }
    }
    if (!copied) {
        g_alarmCustomInvalid = true;
        g_alarmSound = 4;
        SaveState();
        if (wasRinging) StartAlarmSound(true);
        if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
        return;
    }
    g_alarmCustomFile = base;
    g_alarmSound = 4;
    g_alarmCustomInvalid = false;
    SaveState();
    TestAlarmSound(4);
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

static void RefreshTimer() {
    if (g_running || g_timerRunning || g_pomoRunning || g_alarmRinging) {

        UINT ms = g_alarmRinging ? 250
                  : g_mode == MODE_STOPWATCH && g_running ? 33 : 100;
        SetTimer(g_hwnd, 1, ms, nullptr);
    } else KillTimer(g_hwnd, 1);
}
static void UpdateWindowTitle() {
    SetWindowTextW(g_hwnd, L"Study Timer");
}
static void SetMode(int mode) {
    if (mode != g_mode && g_hwnd && g_memDC && g_memBmp &&
        !IsIconic(g_hwnd)) {

        CaptureFrame(g_transOldBmp, g_transOldDC, g_memW, g_memH);
        if (g_transNewDC) { DeleteDC(g_transNewDC); g_transNewDC = nullptr; }
        if (g_transNewBmp) { DeleteObject(g_transNewBmp); g_transNewBmp = nullptr; }
        g_transNewReady = false;
        g_transOldW = g_memW; g_transOldH = g_memH;
        g_transFromMode = g_mode;
        g_transStartMs = EpochMs();
        if (!g_transTimerRes) { timeBeginPeriod(1); g_transTimerRes = true; }
        SetTimer(g_hwnd, 2, 16, nullptr);
    }
    g_mode = mode;
    g_markerCopyHover = g_markerCopyPressed = -1;
    RefreshTimer();
    UpdateWindowTitle();
    SaveState();
    InvalidateRect(g_hwnd, nullptr, FALSE);
}
static void StopAlarm() {
    g_alarmRinging = false;
    StopAlarmSound();
    RefreshTimer();
}
static void FinishTimer() {
    SessSync();
    g_timerRunning = false;
    g_timerRemainingMs = 0;
    g_timerFinished = true;
    g_mode = MODE_TIMER;
    UpdateWindowTitle();
    if (g_alarmOn) {
        g_alarmRinging = true;
        g_flashPhase = true;
        g_lastFlashMs = EpochMs();
        StartAlarmSound(true);
    }
    if (IsIconic(g_hwnd)) ShowWindow(g_hwnd, SW_RESTORE);
    SetForegroundWindow(g_hwnd);
    FLASHWINFO flash = {sizeof(flash), g_hwnd, FLASHW_ALL | FLASHW_TIMERNOFG, 5, 0};
    FlashWindowEx(&flash);
    RefreshTimer();
    SaveState();
    InvalidateRect(g_hwnd, nullptr, FALSE);
}
static void PomoPhaseEnded() {
    SessSync();
    PomoAdvancePhase();
    g_pomoSteadyStart = Clock::now();
    g_pomoRunning = true;
    if (g_alarmOn) StartAlarmSoundTimes(2);
    if (IsIconic(g_hwnd)) ShowWindow(g_hwnd, SW_RESTORE);
    RefreshTimer();
    SaveState();
    InvalidateRect(g_hwnd, nullptr, FALSE);
}
static void PomoSkip() {
    SessSync();
    StopAlarmSound();
    bool wasRunning = g_pomoRunning;
    PomoAdvancePhase();
    g_pomoRunning = wasRunning;
    if (wasRunning) g_pomoSteadyStart = Clock::now();
    RefreshTimer();
    SaveState();
    InvalidateRect(g_hwnd, nullptr, FALSE);
}
static void PomoSetMinutes(int field, int minutes) {
    minutes = std::max(1, std::min(99, minutes));
    int& target = field == 0 ? g_pomoFocusMin : g_pomoBreakMin;
    bool atFull = !g_pomoRunning &&
                  g_pomoRemainingMs == PomoPhaseDurationMs() &&
                  ((field == 0 && g_pomoPhase == PHASE_FOCUS) ||
                   (field == 1 && g_pomoPhase == PHASE_BREAK));
    target = minutes;
    if (atFull) g_pomoRemainingMs = PomoPhaseDurationMs();
    SaveState();
    InvalidateRect(g_hwnd, nullptr, FALSE);
}
static void PomoAdjustField(int delta) {
    if (g_pomoRunning) return;
    int current = g_pomoSelectedField == 0 ? g_pomoFocusMin : g_pomoBreakMin;
    int next = (current - 1 + delta) % 99;
    if (next < 0) next += 99;
    g_pomoFieldFresh = true;
    PomoSetMinutes(g_pomoSelectedField, next + 1);
}
static void PomoTypeDigit(int digit) {
    if (g_pomoRunning) return;
    int current = g_pomoSelectedField == 0 ? g_pomoFocusMin : g_pomoBreakMin;
    if (g_pomoFieldFresh) {
        PomoSetMinutes(g_pomoSelectedField, std::max(1, digit));
        g_pomoFieldFresh = false;
    } else {
        PomoSetMinutes(g_pomoSelectedField, std::min(99, current * 10 + digit));
        if (g_pomoSelectedField < 1) g_pomoSelectedField++;
        g_pomoFieldFresh = true;
    }
}
static void SetDuration(long long ms) {
    if (g_timerRunning || g_alarmRinging) return;
    const long long maxMs = (99LL * 3600 + 59 * 60 + 59) * 1000;
    ms = std::max(0LL, std::min(ms, maxMs));
    g_timerDurationMs = ms;
    g_timerRemainingMs = ms;
    g_timerFinished = false;
    SaveState();
    InvalidateRect(g_hwnd, nullptr, FALSE);
}
static void DurationParts(long long parts[3]) {
    parts[0] = g_timerDurationMs / 3600000;
    parts[1] = (g_timerDurationMs / 60000) % 60;
    parts[2] = (g_timerDurationMs / 1000) % 60;
}
static void ApplyParts(long long parts[3]) {
    parts[0] = std::max(0LL, std::min(parts[0], 99LL));
    parts[1] = std::max(0LL, std::min(parts[1], 59LL));
    parts[2] = std::max(0LL, std::min(parts[2], 59LL));
    SetDuration((parts[0] * 3600 + parts[1] * 60 + parts[2]) * 1000);
}
static void AdjustField(int delta) {
    if (g_timerRunning || g_alarmRinging) return;
    long long parts[3];
    DurationParts(parts);
    long long limit = g_selectedField == 0 ? 100 : 60;
    parts[g_selectedField] = (parts[g_selectedField] + delta) % limit;
    if (parts[g_selectedField] < 0) parts[g_selectedField] += limit;
    g_fieldFresh = true;
    ApplyParts(parts);
}
static void TypeDigit(int digit) {
    if (g_timerRunning || g_alarmRinging) return;
    long long parts[3];
    DurationParts(parts);
    if (g_fieldFresh) {
        parts[g_selectedField] = digit;
        g_fieldFresh = false;
    } else {
        parts[g_selectedField] = parts[g_selectedField] * 10 + digit;
        if (g_selectedField > 0 && parts[g_selectedField] > 59)
            parts[g_selectedField] = 59;
        if (g_selectedField < 2) g_selectedField++;
        g_fieldFresh = true;
    }
    ApplyParts(parts);
}
static void ToggleStartPause() {
    SessSync();
    if (g_mode == MODE_POMODORO) {
        if (g_pomoRunning) {
            g_pomoRemainingMs = PomoRemainingMs();
            g_pomoRunning = false;
            StopAlarmSound();
        } else {
            if (g_pomoRemainingMs <= 0)
                g_pomoRemainingMs = PomoPhaseDurationMs();
            SessNoteStart();
            g_pomoSteadyStart = Clock::now();
            g_pomoRunning = true;
        }
        RefreshTimer();
        SaveState();
        InvalidateRect(g_hwnd, nullptr, FALSE);
        return;
    }
    if (g_mode == MODE_TIMER) {
        if (g_alarmRinging) {
            StopAlarm();
        } else if (g_timerFinished) {
            g_timerFinished = false;
            g_timerRemainingMs = g_timerDurationMs;
            if (g_timerDurationMs > 0) SessNoteStart();
            g_timerSteadyStart = Clock::now();
            g_timerRunning = g_timerDurationMs > 0;
        } else if (g_timerRunning) {
            g_timerRemainingMs = TimerRemainingMs();
            g_timerRunning = false;
        } else {
            if (g_timerRemainingMs <= 0) g_timerRemainingMs = g_timerDurationMs;
            if (g_timerRemainingMs <= 0) return;
            SessNoteStart();
            g_timerSteadyStart = Clock::now();
            g_timerRunning = true;
        }
        RefreshTimer();
        SaveState();
        InvalidateRect(g_hwnd, nullptr, FALSE);
        return;
    }
    if (g_running) {
        g_accumMs = ElapsedMs();
        g_running = false;
    } else {
        SessNoteStart();
        g_steadyStart = Clock::now();
        g_running = true;
    }
    RefreshTimer();
    SaveState();
    InvalidateRect(g_hwnd, nullptr, FALSE);
}
static void AddLap() {
    long long elapsed = ElapsedMs();
    if (elapsed <= 0) return;

    while (g_lapSessions.size() < g_laps.size())
        g_lapSessions.push_back(L"");
    g_laps.push_back(elapsed);
    g_lapSessions.push_back(
        g_activeSession >= 0 &&
                g_activeSession < (int)g_sessions.size()
            ? g_sessions[g_activeSession].name
            : std::wstring(L"*"));
    g_scrollPx = 0;
    SaveState();
    InvalidateRect(g_hwnd, nullptr, FALSE);
}
static void Restart() {
    SessSync();
    if (g_mode == MODE_POMODORO) {
        StopAlarmSound();
        g_pomoRemainingMs = PomoPhaseDurationMs();
        g_pomoSteadyStart = Clock::now();
        g_pomoRunning = true;
        RefreshTimer();
        SaveState();
        InvalidateRect(g_hwnd, nullptr, FALSE);
        return;
    }
    if (g_mode == MODE_TIMER) {
        StopAlarm();
        g_timerFinished = false;
        g_timerRemainingMs = g_timerDurationMs;
        g_timerSteadyStart = Clock::now();
        g_timerRunning = g_timerDurationMs > 0;
        RefreshTimer();
        SaveState();
        InvalidateRect(g_hwnd, nullptr, FALSE);
        return;
    }
    g_accumMs = 0;
    g_laps.clear(); g_lapSessions.clear();
    g_scrollPx = 0;
    g_markerCopyHover = g_markerCopyPressed = g_markerCopiedIdx = -1;
    g_steadyStart = Clock::now();
    g_running = true;
    RefreshTimer();
    SaveState();
    InvalidateRect(g_hwnd, nullptr, FALSE);
}
static void ResetAll() {
    SessSync();
    if (g_mode == MODE_POMODORO) {
        StopAlarmSound();
        g_pomoRunning = false;
        g_pomoPhase = PHASE_FOCUS;
        g_pomoCycle = 1;
        g_pomoRemainingMs = PomoPhaseDurationMs();
        RefreshTimer();
        SaveState();
        InvalidateRect(g_hwnd, nullptr, FALSE);
        return;
    }
    if (g_mode == MODE_TIMER) {
        StopAlarm();
        g_timerRunning = false;
        g_timerFinished = false;
        g_timerRemainingMs = g_timerDurationMs;
        RefreshTimer();
        SaveState();
        InvalidateRect(g_hwnd, nullptr, FALSE);
        return;
    }
    g_running = false;
    g_accumMs = 0;
    g_laps.clear(); g_lapSessions.clear();
    g_scrollPx = 0;
    g_markerCopyHover = g_markerCopyPressed = g_markerCopiedIdx = -1;
    RefreshTimer();
    SaveState();
    InvalidateRect(g_hwnd, nullptr, FALSE);
}
static void CopyTime() {
    CopyTextToClipboard(FormatFull(
        g_mode == MODE_TIMER ? TimerRemainingMs()
        : g_mode == MODE_POMODORO ? PomoRemainingMs() : ElapsedMs()));
}
static void ExportSessionsCsv() {
    if (g_sessions.empty()) return;
    SessSync();
    static const wchar_t* const kCsvFileName[UI_LANG_COUNT] = {
        L"sessions.csv", L"sessoes.csv", L"sesiones.csv",
        L"sessions.csv", L"sitzungen.csv", L"sessioni.csv",
    };
    static const wchar_t* const kCsvFilter[UI_LANG_COUNT] = {
        L"CSV file\0*.csv\0All files\0*.*\0",
        L"Arquivo CSV\0*.csv\0Todos os arquivos\0*.*\0",
        L"Archivo CSV\0*.csv\0Todos los archivos\0*.*\0",
        L"Fichier CSV\0*.csv\0Tous les fichiers\0*.*\0",
        L"CSV-Datei\0*.csv\0Alle Dateien\0*.*\0",
        L"File CSV\0*.csv\0Tutti i file\0*.*\0",
    };
    wchar_t file[MAX_PATH];
    wcscpy_s(file, kCsvFileName[LangIdx()]);
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = kCsvFilter[LangIdx()];
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"csv";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) return;
    std::ofstream f(file, std::ios::binary | std::ios::trunc);
    if (!f) return;
    f << "\xEF\xBB\xBF";
    f << SessSessionsCsv();
}
static void UpdateEffectiveScale(int w, int h) {
    if (g_baseScale <= 0 || w <= 0 || h <= 0) return;
    if (g_mini) {
        g_scale = g_baseScale;
        return;
    }

    float logicalW = w / g_baseScale, logicalH = h / g_baseScale;
    float factor = std::min(logicalW / 460.0f, logicalH / 700.0f);
    factor = std::max(0.75f, std::min(factor, 2.0f));
    g_scale = g_baseScale * factor;
}
static void ToggleFullscreen() {
    if (g_mini) return;
    if (!g_fullscreen) {
        GetWindowRect(g_hwnd, &g_preFullRect);
        g_preFullMaximized = IsZoomed(g_hwnd) != FALSE;
        WINDOWPLACEMENT wp = {};
        wp.length = sizeof(wp);
        if (GetWindowPlacement(g_hwnd, &wp))
            g_preFullNormalRect = wp.rcNormalPosition;
        else
            g_preFullNormalRect = g_preFullRect;
        HMONITOR mon = MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi = {};
        mi.cbSize = sizeof(mi);
        if (!GetMonitorInfoW(mon, &mi)) return;
        g_fullscreen = true;
        SetWindowPos(g_hwnd, HWND_TOPMOST, mi.rcMonitor.left, mi.rcMonitor.top,
                     mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top,
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    } else {
        g_fullscreen = false;
        SetWindowPos(g_hwnd, HWND_NOTOPMOST,
                     g_preFullNormalRect.left, g_preFullNormalRect.top,
                     g_preFullNormalRect.right - g_preFullNormalRect.left,
                     g_preFullNormalRect.bottom - g_preFullNormalRect.top,
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        if (g_preFullMaximized) ShowWindow(g_hwnd, SW_MAXIMIZE);
    }
    SaveState();
    InvalidateRect(g_hwnd, nullptr, FALSE);
}
static void ToggleMaximize() {
    if (g_mini) return;
    if (g_fullscreen) { ToggleFullscreen(); return; }
    ShowWindow(g_hwnd, IsZoomed(g_hwnd) ? SW_RESTORE : SW_MAXIMIZE);
    SaveState();
    InvalidateRect(g_hwnd, nullptr, FALSE);
}
static void EnterMini() {
    if (g_mini || !g_hwnd || g_helpOpen || g_soundOpen ||
        g_pomoInfoOpen || g_langOpen || g_sessUi != SESS_NONE)
        return;
    RECT cur = {0, 0, 0, 0};
    GetWindowRect(g_hwnd, &cur);
    g_preMiniFullscreen = g_fullscreen;
    if (g_fullscreen) {
        g_preMiniNormalRect = g_preFullNormalRect;
        g_preMiniMaximized = g_preFullMaximized;
        g_fullscreen = false;
    } else {
        g_preMiniMaximized = IsZoomed(g_hwnd) != FALSE;
        WINDOWPLACEMENT wp = {};
        wp.length = sizeof(wp);
        if (GetWindowPlacement(g_hwnd, &wp))
            g_preMiniNormalRect = wp.rcNormalPosition;
        else
            g_preMiniNormalRect = cur;
    }
    TransCleanup();
    if (IsZoomed(g_hwnd)) ShowWindow(g_hwnd, SW_RESTORE);
    int miniW = (int)(320 * g_baseScale + 0.5f);
    int miniH = (int)(180 * g_baseScale + 0.5f);
    int x = g_hasMiniPos ? g_miniSavedX : cur.left;
    int y = g_hasMiniPos ? g_miniSavedY : cur.top;
    RECT virt = {GetSystemMetrics(SM_XVIRTUALSCREEN),
                 GetSystemMetrics(SM_YVIRTUALSCREEN),
                 GetSystemMetrics(SM_XVIRTUALSCREEN) +
                     GetSystemMetrics(SM_CXVIRTUALSCREEN),
                 GetSystemMetrics(SM_YVIRTUALSCREEN) +
                     GetSystemMetrics(SM_CYVIRTUALSCREEN)};
    x = std::max((int)virt.left,
                 std::min(x, (int)virt.right - miniW));
    y = std::max((int)virt.top,
                 std::min(y, (int)virt.bottom - miniH));
    g_mini = true;
    g_hoverBtn = BTN_NONE;
    g_pressedBtn = BTN_NONE;
    g_markerCopyHover = g_markerCopyPressed = -1;
    UpdateEffectiveScale(miniW, miniH);
    SetWindowPos(g_hwnd, HWND_TOPMOST, x, y, miniW, miniH,
                 SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    SaveState();
    InvalidateRect(g_hwnd, nullptr, FALSE);
}
static void ExitMini() {
    if (!g_mini || !g_hwnd) return;
    RECT cur = {0, 0, 0, 0};
    if (GetWindowRect(g_hwnd, &cur)) {
        g_miniSavedX = cur.left;
        g_miniSavedY = cur.top;
        g_hasMiniPos = true;
    }
    g_mini = false;
    g_hoverBtn = BTN_NONE;
    g_pressedBtn = BTN_NONE;
    if (g_preMiniFullscreen) {
        g_fullscreen = true;
        g_preFullNormalRect = g_preMiniNormalRect;
        g_preFullMaximized = g_preMiniMaximized;
        HMONITOR mon = MonitorFromRect(&g_preMiniNormalRect,
                                       MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi = {};
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(mon, &mi)) {
            UpdateEffectiveScale(mi.rcMonitor.right - mi.rcMonitor.left,
                                 mi.rcMonitor.bottom - mi.rcMonitor.top);
            SetWindowPos(g_hwnd, HWND_TOPMOST, mi.rcMonitor.left,
                         mi.rcMonitor.top,
                         mi.rcMonitor.right - mi.rcMonitor.left,
                         mi.rcMonitor.bottom - mi.rcMonitor.top,
                         SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        } else {
            g_fullscreen = false;
            SetWindowPos(g_hwnd, HWND_NOTOPMOST,
                         g_preMiniNormalRect.left,
                         g_preMiniNormalRect.top,
                         g_preMiniNormalRect.right -
                             g_preMiniNormalRect.left,
                         g_preMiniNormalRect.bottom -
                             g_preMiniNormalRect.top,
                         SWP_FRAMECHANGED | SWP_SHOWWINDOW);
            if (g_preMiniMaximized) ShowWindow(g_hwnd, SW_MAXIMIZE);
        }
    } else {
        UpdateEffectiveScale(g_preMiniNormalRect.right -
                                 g_preMiniNormalRect.left,
                             g_preMiniNormalRect.bottom -
                                 g_preMiniNormalRect.top);
        SetWindowPos(g_hwnd, HWND_NOTOPMOST, g_preMiniNormalRect.left,
                     g_preMiniNormalRect.top,
                     g_preMiniNormalRect.right - g_preMiniNormalRect.left,
                     g_preMiniNormalRect.bottom - g_preMiniNormalRect.top,
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        if (g_preMiniMaximized) ShowWindow(g_hwnd, SW_MAXIMIZE);
    }
    SaveState();
    InvalidateRect(g_hwnd, nullptr, FALSE);
}
static void ToggleMini() {
    if (g_mini) ExitMini();
    else EnterMini();
}
static void SelectLanguage(int idx) {
    if (idx < 0 || idx >= UI_LANG_COUNT) return;
    g_lang = idx;
    g_langOpen = false;
    g_langHover = -1;
    g_hoverBtn = BTN_NONE;
    SaveState();
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}
static void DoButton(int id) {
    if (id != BTN_LANG) { g_langOpen = false; g_langHover = -1; }
    switch (id) {
        case BTN_SESSION_PILL:
            SessSync();
            g_sessScroll = 0;
            g_sessUi = SESS_DROPDOWN;
            InvalidateRect(g_hwnd, nullptr, FALSE);
            break;
        case BTN_SESSION_INFO:
            g_sessReturnUi = SESS_NONE;
            g_sessUi = SESS_INFO;
            g_infoScroll = 0;
            InvalidateRect(g_hwnd, nullptr, FALSE);
            break;
        case BTN_RANKING:
            SessSync();
            g_rankScroll = 0;
            g_rankingExportOpen = false;
            g_chartPeriodOpen = false;
            SessChartTipClear();
            g_sessUi = SESS_RANKING;
            InvalidateRect(g_hwnd, nullptr, FALSE);
            break;
        case BTN_HELP:
            g_helpOpen = !g_helpOpen;
            if (g_helpOpen) g_helpScroll = 0;
            InvalidateRect(g_hwnd, nullptr, FALSE);
            break;
        case BTN_HELP_CLOSE:
            g_helpOpen = false;
            InvalidateRect(g_hwnd, nullptr, FALSE);
            break;
        case BTN_MODE_SW: SetMode(MODE_STOPWATCH); break;
        case BTN_MODE_TIMER: SetMode(MODE_TIMER); break;
        case BTN_MODE_POMO: SetMode(MODE_POMODORO); break;
        case BTN_SKIP: PomoSkip(); break;
        case BTN_POMO_INFO:
            g_pomoInfoOpen = true;
            g_pomoInfoScroll = 0;
            InvalidateRect(g_hwnd, nullptr, FALSE);
            break;
        case BTN_POMO_INFO_CLOSE:
            g_pomoInfoOpen = false;
            InvalidateRect(g_hwnd, nullptr, FALSE);
            break;
        case BTN_POMO_FIELD_FOCUS: case BTN_POMO_FIELD_BREAK:
            g_pomoSelectedField = id - BTN_POMO_FIELD_FOCUS;
            g_pomoFieldFresh = true;
            InvalidateRect(g_hwnd, nullptr, FALSE);
            break;
        case BTN_FIELD_H: case BTN_FIELD_M: case BTN_FIELD_S:
            g_selectedField = id - BTN_FIELD_H;
            g_fieldFresh = true;
            InvalidateRect(g_hwnd, nullptr, FALSE);
            break;
        case BTN_ALARM_TOGGLE:
            g_alarmOn = !g_alarmOn;
            if (!g_alarmOn) { StopAlarm(); StopAlarmSound(); }
            SaveState();
            InvalidateRect(g_hwnd, nullptr, FALSE);
            break;
        case BTN_SOUND:
            g_soundOpen = true;
            InvalidateRect(g_hwnd, nullptr, FALSE);
            break;
        case BTN_SOUND_CLOSE: CloseSoundPicker(); break;
        case BTN_SOUND_CHOOSE: ChooseCustomAlarmFile(); break;
        case BTN_SOUND_ROW0: case BTN_SOUND_ROW1: case BTN_SOUND_ROW2:
        case BTN_SOUND_ROW3: case BTN_SOUND_ROW4:

            if (id == BTN_SOUND_ROW4 && !AlarmCustomExists())
                ChooseCustomAlarmFile();
            else
                SelectAlarmSound(id - BTN_SOUND_ROW0, false);
            break;
        case BTN_SOUND_PLAY0: case BTN_SOUND_PLAY1: case BTN_SOUND_PLAY2:
        case BTN_SOUND_PLAY3: case BTN_SOUND_PLAY4:

            SelectAlarmSound(id - BTN_SOUND_PLAY0, true);
            break;
        case BTN_MAIN: ToggleStartPause(); break;
        case BTN_LAP: AddLap(); break;
        case BTN_RESTART: Restart(); break;
        case BTN_RESET: ResetAll(); break;
        case BTN_CLEAR_LAPS:
            g_laps.clear(); g_lapSessions.clear(); g_scrollPx = 0;
            g_markerCopyHover = g_markerCopyPressed = g_markerCopiedIdx = -1;
            SaveState();
            InvalidateRect(g_hwnd, nullptr, FALSE);
            break;
        case BTN_LANG:
            g_langOpen = !g_langOpen;
            g_langHover = g_langOpen ? g_lang : -1;
            InvalidateRect(g_hwnd, nullptr, FALSE);
            break;
        case BTN_THEME:
            g_dark = !g_dark; SaveState();
            InvalidateRect(g_hwnd, nullptr, FALSE);
            break;
        case BTN_MAX: ToggleMaximize(); break;
        case BTN_MINI: ToggleMini(); break;
        case BTN_MINI_EXIT: ExitMini(); break;
        case BTN_MINI_PLAY: ToggleStartPause(); break;
        case BTN_MINI_CLOSE:
            PostMessageW(g_hwnd, WM_CLOSE, 0, 0);
            break;
        case BTN_GITHUB:
            ShellExecuteW(g_hwnd, L"open", L"https://github.com/Felpscripter",
                          nullptr, nullptr, SW_SHOWNORMAL);
            break;
        case BTN_MIN:
            if (g_fullscreen) ToggleFullscreen();
            ShowWindow(g_hwnd, SW_MINIMIZE);
            break;
        case BTN_CLOSE: PostMessageW(g_hwnd, WM_CLOSE, 0, 0); break;
    }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            Paint(hwnd);
            return 0;
        case WM_TIMER:
            if (wp == 5) {
                if (g_sessUi == SESS_EDIT) {
                    g_editBlink = !g_editBlink;
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else KillTimer(hwnd, 5);
                return 0;
            }
            if (wp == 4) {
                KillTimer(hwnd, 4);
                if (EpochMs() >= g_markerCopiedUntilMs)
                    g_markerCopiedIdx = -1;
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (wp == 3) {
                long long now = EpochMs();
                float dt = g_hoverLastMs ? (float)(now - g_hoverLastMs) : 16.0f;
                g_hoverLastMs = now;
                float rate = 1.0f - expf(-dt / 45.0f);
                bool busy = false;
                const int ids[] = {BTN_LAP, BTN_MAIN, BTN_RESTART, BTN_SKIP,
                                   BTN_RESET};
                for (int id : ids) {
                    float target = !ButtonEnabled(id) ? 0.0f
                                   : g_pressedBtn == id ? -0.4f
                                   : g_hoverBtn == id ? 1.0f : 0.0f;
                    float& amt = g_btnAmt[id];
                    amt += (target - amt) * rate;
                    if (fabsf(target - amt) < 0.002f) amt = target;
                    else busy = true;
                }
                if (!busy) {
                    KillTimer(hwnd, 3); g_hoverLastMs = 0;
                    if (g_hoverTimerRes) {
                        timeEndPeriod(1); g_hoverTimerRes = false;
                    }
                }

                if (g_mini) {
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                RECT rc; GetClientRect(hwnd, &rc);
                Layout L = ComputeLayout((float)rc.right, (float)rc.bottom);
                RectF row = L.lapBtn;
                row.Union(row, row, L.mainBtn);
                row.Union(row, row, L.restartBtn);
                if (L.skipBtn.Width > 0) row.Union(row, row, L.skipBtn);
                if (L.resetBtn.Width > 0) row.Union(row, row, L.resetBtn);
                RECT dirty = {(LONG)row.X - 14, (LONG)row.Y - 14,
                              (LONG)row.GetRight() + 14,
                              (LONG)row.GetBottom() + 14};
                InvalidateRect(hwnd, &dirty, FALSE);
                return 0;
            }
            if (wp == 2) {
                if (TransEase() >= 1.0f) TransCleanup();
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (wp == 1) {
                if (g_pomoRunning && PomoRemainingMs() <= 0) {
                    PomoPhaseEnded();
                    return 0;
                }
                if (g_timerRunning && TimerRemainingMs() <= 0) {
                    FinishTimer();
                    return 0;
                }
                bool currentRunning = g_mode == MODE_TIMER ? g_timerRunning
                                      : g_mode == MODE_POMODORO ? g_pomoRunning
                                                               : g_running;
                if (currentRunning && g_mini) {
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (currentRunning) {

                    RECT rc; GetClientRect(hwnd, &rc);
                    Layout L = ComputeLayout((float)rc.right, (float)rc.bottom);
                    RECT dirty = {(LONG)L.ring.X - 4, (LONG)L.ring.Y - 4,
                                  (LONG)L.ring.GetRight() + 4, (LONG)L.ring.GetBottom() + 4};
                    InvalidateRect(hwnd, &dirty, FALSE);

                    if (g_mode == MODE_STOPWATCH && ElapsedMs() < 100) {
                        RECT rb = {(LONG)L.resetBtn.X - 4,
                                   (LONG)L.resetBtn.Y - 4,
                                   (LONG)L.resetBtn.GetRight() + 4,
                                   (LONG)L.resetBtn.GetBottom() + 4};
                        InvalidateRect(hwnd, &rb, FALSE);
                    }
                }
                if ((g_sessUi == SESS_DROPDOWN ||
                     g_sessUi == SESS_RANKING) &&
                    g_activeSession >= 0 && SessIsCounting()) {
                    static long long lastSessTickMs = 0;
                    long long nowMs = EpochMs();
                    if (nowMs - lastSessTickMs >= 200) {
                        lastSessTickMs = nowMs;
                        RECT rc; GetClientRect(hwnd, &rc);
                        Layout L = ComputeLayout((float)rc.right,
                                                 (float)rc.bottom);
                        RectF area = g_sessUi == SESS_DROPDOWN
                            ? SessPanelRect(L.sessionPill, g_scale)
                            : SessRankingCard(g_scale);
                        RECT dirty = {(LONG)area.X - 2, (LONG)area.Y - 2,
                                      (LONG)area.GetRight() + 2,
                                      (LONG)area.GetBottom() + 2};
                        InvalidateRect(hwnd, &dirty, FALSE);
                    }
                }
                if (g_alarmRinging && EpochMs() - g_lastFlashMs > 500) {
                    g_lastFlashMs = EpochMs();
                    g_flashPhase = !g_flashPhase;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                if ((g_running || g_timerRunning || g_pomoRunning) &&
                    EpochMs() - g_lastSaveMs > 1000)
                    SaveState();
            }
            return 0;
        case WM_MOUSEMOVE: {
            float x = (float)GET_X_LPARAM(lp), y = (float)GET_Y_LPARAM(lp);
            RECT rc; GetClientRect(hwnd, &rc);
            Layout L = ComputeLayout((float)rc.right, (float)rc.bottom);
            if (g_editDragging && (wp & MK_LBUTTON)) {
                EditSetCaret(EditPosAt(x), true);
                SetCursor(LoadCursorW(nullptr, IDC_IBEAM));
                return 0;
            }
            if (g_sessUi != SESS_NONE) {
                g_markerCopyHover = -1;
                int kind, idx;
                SessHit(L, g_scale, x, y, kind, idx);
                int winHit = HitButton(L, x, y);

                bool tipChanged = g_sessUi == SESS_RANKING &&
                                  SessChartTipUpdate(g_scale, x, y,
                                                     false);
                if (kind != g_sessHoverKind || idx != g_sessHoverIdx ||
                    winHit != g_hoverBtn || tipChanged) {
                    g_sessHoverKind = kind;
                    g_sessHoverIdx = idx;
                    g_hoverBtn = winHit;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                SetCursor(LoadCursorW(nullptr,
                    (g_sessUi == SESS_EDIT &&
                     Inside(EditInputRect(g_scale), x, y))
                        ? IDC_IBEAM
                    : (kind != 0 || winHit != BTN_NONE ||
                       (g_sessUi == SESS_RANKING && g_chartTipBar >= 0))
                        ? IDC_HAND : IDC_ARROW));
                if (!g_trackingMouse) {
                    TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, hwnd, 0};
                    TrackMouseEvent(&tme);
                    g_trackingMouse = true;
                }
                return 0;
            }
            if (g_langOpen && !g_helpOpen && !g_pomoInfoOpen &&
                !g_soundOpen) {
                int hit = HitButton(L, x, y);
                int item = hit >= BTN_LANG_ITEM0 &&
                                   hit <= BTN_LANG_ITEM5
                               ? hit - BTN_LANG_ITEM0 : -1;
                if (hit != g_hoverBtn || item != g_langHover) {
                    g_hoverBtn = hit;
                    g_langHover = item;
                    g_markerCopyHover = -1;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                SetCursor(LoadCursorW(
                    nullptr, hit != BTN_NONE ? IDC_HAND : IDC_ARROW));
                if (!g_trackingMouse) {
                    TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, hwnd, 0};
                    TrackMouseEvent(&tme);
                    g_trackingMouse = true;
                }
                return 0;
            }
            int hit = HitButton(L, x, y);
            int markerIdx = hit == BTN_MARKER_COPY
                                ? MarkerCopyHit(L, x, y) : -1;
            if (hit != g_hoverBtn || markerIdx != g_markerCopyHover) {
                g_hoverBtn = hit;
                g_markerCopyHover = markerIdx;
                KickHoverAnim();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            SetCursor(LoadCursorW(nullptr, (hit != BTN_NONE && ButtonEnabled(hit))
                                              ? IDC_HAND : IDC_ARROW));
            if (!g_trackingMouse) {
                TRACKMOUSEEVENT tme = {sizeof(tme), TME_LEAVE, hwnd, 0};
                TrackMouseEvent(&tme);
                g_trackingMouse = true;
            }
            return 0;
        }
        case WM_MOUSELEAVE:
            g_trackingMouse = false;
            g_markerCopyHover = -1;
            g_langHover = -1;
            g_sessHoverKind = 0;
            g_sessHoverIdx = -2;
            if (g_chartTipBar >= 0) {
                SessChartTipClear();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            if (g_hoverBtn != BTN_NONE) {
                g_hoverBtn = BTN_NONE;
                KickHoverAnim();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_LBUTTONDOWN: {
            float x = (float)GET_X_LPARAM(lp), y = (float)GET_Y_LPARAM(lp);
            RECT rc; GetClientRect(hwnd, &rc);
            Layout L = ComputeLayout((float)rc.right, (float)rc.bottom);
            if (g_sessUi != SESS_NONE) {
                int winHit = HitButton(L, x, y);
                if (winHit == BTN_CLOSE || winHit == BTN_MAX ||
                    winHit == BTN_MIN) {
                    g_pressedBtn = winHit;
                    SetCapture(hwnd);
                    InvalidateRect(hwnd, nullptr, FALSE);
                    SetFocus(hwnd);
                    return 0;
                }
                int kind, idx;
                SessHit(L, g_scale, x, y, kind, idx);
                if (g_sessUi == SESS_INFO && kind == 0 &&
                    !Inside(SessInfoCardRect(g_scale), x, y))
                    kind = 12;
                if (g_sessUi == SESS_RANKING && kind == 0)

                    SessChartTipUpdate(g_scale, x, y, true);
                if (g_sessUi == SESS_EDIT &&
                    Inside(EditInputRect(g_scale), x, y)) {
                    int pos = EditPosAt(x);
                    if (!(GetKeyState(VK_SHIFT) & 0x8000))
                        g_editAnchor = pos;
                    g_editCaret = pos;
                    g_editDragging = true;
                    SetCapture(hwnd);
                    EditBlinkReset();
                    InvalidateRect(hwnd, nullptr, FALSE);
                    SetFocus(hwnd);
                    return 0;
                }
                SessHandleClick(kind, idx);
                SetFocus(hwnd);
                return 0;
            }
            if (g_soundOpen && !Inside(L.soundCard, x, y)) {
                CloseSoundPicker();
                return 0;
            }
            if (g_helpOpen && !Inside(L.helpCard, x, y) && !Inside(L.helpBtn, x, y)) {
                g_helpOpen = false;
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (g_pomoInfoOpen && !Inside(L.pomoInfoCard, x, y)) {
                g_pomoInfoOpen = false;
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (g_langOpen && !g_helpOpen && !g_pomoInfoOpen &&
                !g_soundOpen) {
                int item = LangMenuHit(L, g_scale, x, y);
                if (item >= 0) {
                    SelectLanguage(item);
                    SetFocus(hwnd);
                    return 0;
                }
                if (Inside(L.langBtn, x, y)) {
                    g_langOpen = false;
                    g_langHover = -1;
                    InvalidateRect(hwnd, nullptr, FALSE);
                    SetFocus(hwnd);
                    return 0;
                }
                if (Inside(LangMenuRect(L, g_scale), x, y)) {
                    SetFocus(hwnd);
                    return 0;
                }

                g_langOpen = false;
                g_langHover = -1;
                int winHit = HitButton(L, x, y);
                if (winHit != BTN_CLOSE && winHit != BTN_MAX &&
                    winHit != BTN_MIN) {
                    InvalidateRect(hwnd, nullptr, FALSE);
                    SetFocus(hwnd);
                    return 0;
                }
            }
            int hit = HitButton(L, x, y);
            if (hit != BTN_NONE && ButtonEnabled(hit)) {
                g_pressedBtn = hit;
                g_markerCopyPressed = hit == BTN_MARKER_COPY
                                          ? MarkerCopyHit(L, x, y) : -1;
                KickHoverAnim();
                SetCapture(hwnd);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            SetFocus(hwnd);
            return 0;
        }
        case WM_LBUTTONUP: {
            if (g_editDragging) {
                g_editDragging = false;
                ReleaseCapture();
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            float x = (float)GET_X_LPARAM(lp), y = (float)GET_Y_LPARAM(lp);
            RECT rc; GetClientRect(hwnd, &rc);
            Layout L = ComputeLayout((float)rc.right, (float)rc.bottom);
            int hit = HitButton(L, x, y);
            int pressed = g_pressedBtn;
            g_pressedBtn = BTN_NONE;
            KickHoverAnim();
            ReleaseCapture();
            InvalidateRect(hwnd, nullptr, FALSE);
            if (pressed == BTN_MARKER_COPY) {
                if (hit == pressed &&
                    MarkerCopyHit(L, x, y) == g_markerCopyPressed)
                    CopyMarkerTime(g_markerCopyPressed);
                g_markerCopyPressed = -1;
            } else if (pressed != BTN_NONE && hit == pressed &&
                       ButtonEnabled(pressed)) {
                DoButton(pressed);
            }
            return 0;
        }
        case WM_LBUTTONDBLCLK: {
            if (g_sessUi == SESS_EDIT) {
                float x = (float)GET_X_LPARAM(lp),
                      y = (float)GET_Y_LPARAM(lp);
                if (Inside(EditInputRect(g_scale), x, y)) {
                    g_editAnchor = 0;
                    EditSetCaret((int)g_editText.size(), true);
                }
                return 0;
            }
            if (g_mini) {
                float x = (float)GET_X_LPARAM(lp),
                      y = (float)GET_Y_LPARAM(lp);
                RECT rc; GetClientRect(hwnd, &rc);
                Layout L = ComputeLayout((float)rc.right,
                                         (float)rc.bottom);
                if (HitButton(L, x, y) == BTN_NONE) ExitMini();
                return 0;
            }
            if (g_sessUi != SESS_NONE || g_soundOpen || g_helpOpen ||
                g_pomoInfoOpen)
                return 0;
            float x = (float)GET_X_LPARAM(lp), y = (float)GET_Y_LPARAM(lp);
            RECT rc; GetClientRect(hwnd, &rc);
            Layout L = ComputeLayout((float)rc.right, (float)rc.bottom);
            if (g_langOpen) {
                bool ring = Inside(L.ring, x, y) &&
                            !Inside(LangMenuRect(L, g_scale), x, y);
                g_langOpen = false;
                g_langHover = -1;
                if (ring) ToggleFullscreen();
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (Inside(L.ring, x, y)) ToggleFullscreen();
            return 0;
        }
        case WM_MOUSEWHEEL: {
            if (g_mini) return 0;
            if (g_langOpen) {
                g_langOpen = false;
                g_langHover = -1;
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (g_helpOpen) {
                int d = GET_WHEEL_DELTA_WPARAM(wp);
                g_helpScroll = std::max(0.0f, g_helpScroll +
                    (d < 0 ? 54.0f : -54.0f) * g_scale);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (g_soundOpen) return 0;
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            if (g_pomoInfoOpen) {
                g_pomoInfoScroll = std::max(0.0f, g_pomoInfoScroll +
                    (delta < 0 ? 54.0f : -54.0f) * g_scale);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (g_sessUi == SESS_INFO) {
                g_infoScroll = std::max(0.0f, g_infoScroll +
                    (delta < 0 ? 54.0f : -54.0f) * g_scale);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (g_sessUi == SESS_RANKING) {
                g_rankingExportOpen = false;
                g_chartPeriodOpen = false;
                SessChartTipClear();
                int maxScroll = std::max(
                    0, (int)g_sessions.size() -
                           SessRankingVisible(g_scale));
                g_rankScroll = std::max(0, std::min(
                    g_rankScroll + (delta < 0 ? 1 : -1), maxScroll));
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (g_sessUi == SESS_DROPDOWN) {
                int total = SessListCount() + 1;
                int vis = std::min(total, 7);
                int maxScroll = std::max(0, total - vis);
                g_sessScroll = std::max(0, std::min(
                    g_sessScroll + (delta < 0 ? 1 : -1), maxScroll));
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (g_sessUi != SESS_NONE) return 0;
            if (g_mode == MODE_POMODORO) {
                POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                ScreenToClient(hwnd, &pt);
                RECT rc; GetClientRect(hwnd, &rc);
                Layout L = ComputeLayout((float)rc.right, (float)rc.bottom);
                for (int i = 0; i < 2; ++i) {
                    if (Inside(L.pomoFieldRect[i], (float)pt.x, (float)pt.y)) {
                        g_pomoSelectedField = i;
                        PomoAdjustField(delta > 0 ? 1 : -1);
                        return 0;
                    }
                }
                return 0;
            }
            if (g_mode == MODE_TIMER) {
                POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                ScreenToClient(hwnd, &pt);
                RECT rc; GetClientRect(hwnd, &rc);
                Layout L = ComputeLayout((float)rc.right, (float)rc.bottom);
                for (int i = 0; i < 3; ++i) {
                    if (Inside(L.fieldRect[i], (float)pt.x, (float)pt.y)) {
                        g_selectedField = i;
                        AdjustField(delta > 0 ? 1 : -1);
                        return 0;
                    }
                }
                return 0;
            }
            g_scrollPx -= delta / 120.0f * 48.0f * g_scale;
            if (g_scrollPx < 0) g_scrollPx = 0;
            g_markerCopyHover = -1;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_CHAR: {
            if (g_sessUi == SESS_EDIT && wp >= 32 && wp != 127 &&
                !(GetKeyState(VK_CONTROL) & 0x8000)) {
                EditInsert(std::wstring(1, (wchar_t)wp));
            }
            return 0;
        }
        case WM_KEYDOWN: {
            if (g_sessUi == SESS_EDIT) {
                bool ctrl = GetKeyState(VK_CONTROL) & 0x8000;
                bool shift = GetKeyState(VK_SHIFT) & 0x8000;
                if (wp == VK_ESCAPE) {
                    g_sessUi = g_sessReturnUi;
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (wp == VK_RETURN) {
                    SessConfirmEdit();
                } else if (ctrl && wp == 'A') {
                    g_editAnchor = 0;
                    EditSetCaret((int)g_editText.size(), true);
                } else if (ctrl && (wp == 'C' || wp == 'X')) {
                    if (g_editAnchor != g_editCaret) {
                        CopyTextToClipboard(g_editText.substr(
                            EditSelStart(), EditSelEnd() - EditSelStart()));
                        if (wp == 'X') {
                            EditDeleteSelection();
                            g_editError = false;
                            EditBlinkReset();
                            InvalidateRect(hwnd, nullptr, FALSE);
                        }
                    }
                } else if (ctrl && wp == 'V') {
                    EditInsert(EditClipboardText());
                } else if (wp == VK_LEFT) {
                    if (!shift && g_editAnchor != g_editCaret)
                        EditSetCaret(EditSelStart(), false);
                    else EditSetCaret(g_editCaret - 1, shift);
                } else if (wp == VK_RIGHT) {
                    if (!shift && g_editAnchor != g_editCaret)
                        EditSetCaret(EditSelEnd(), false);
                    else EditSetCaret(g_editCaret + 1, shift);
                } else if (wp == VK_HOME) {
                    EditSetCaret(0, shift);
                } else if (wp == VK_END) {
                    EditSetCaret((int)g_editText.size(), shift);
                } else if (wp == VK_BACK) {
                    if (!EditDeleteSelection() && g_editCaret > 0) {
                        g_editText.erase(g_editCaret - 1, 1);
                        --g_editCaret;
                        g_editAnchor = g_editCaret;
                    }
                    g_editError = false;
                    EditBlinkReset();
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (wp == VK_DELETE) {
                    if (!EditDeleteSelection() &&
                        g_editCaret < (int)g_editText.size())
                        g_editText.erase(g_editCaret, 1);
                    g_editError = false;
                    EditBlinkReset();
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
            if (g_sessUi != SESS_NONE) {
                if (wp == VK_ESCAPE) {
                    if (g_sessUi == SESS_RANKING)
                        SessChartTipClear();
                    if (g_sessUi == SESS_RANKING &&
                        (g_rankingExportOpen || g_chartPeriodOpen)) {
                        g_rankingExportOpen = false;
                        g_chartPeriodOpen = false;
                    } else if (g_sessUi == SESS_INFO)
                        g_sessUi = g_sessReturnUi;
                    else if (g_sessUi == SESS_DELETE)
                        g_sessUi = SESS_DROPDOWN;
                    else { g_sessUi = SESS_NONE; g_rankingExportOpen = false; g_chartPeriodOpen = false; }
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (wp == VK_RETURN) {
                    if (g_sessUi == SESS_DELETE) SessHandleClick(11, -2);
                } else if (wp == VK_F11) {
                    ToggleFullscreen();
                }
                return 0;
            }
            if (g_langOpen && !g_soundOpen && !g_helpOpen &&
                !g_pomoInfoOpen) {
                if (wp == VK_ESCAPE) {
                    g_langOpen = false;
                    g_langHover = -1;
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                if (wp == VK_DOWN || wp == VK_UP) {
                    int cur = g_langHover >= 0 ? g_langHover : g_lang;
                    g_langHover = (cur + (wp == VK_DOWN ? 1 : -1) +
                                   UI_LANG_COUNT) % UI_LANG_COUNT;
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                if (wp == VK_RETURN) {
                    SelectLanguage(g_langHover >= 0 ? g_langHover
                                                    : g_lang);
                    return 0;
                }
            }
            if (lp & (1 << 30)) return 0;
            if (g_soundOpen) {
                if (wp == VK_ESCAPE) {
                    CloseSoundPicker();
                } else if (wp == VK_F11) {
                    ToggleFullscreen();
                }
                return 0;
            }
            if (g_helpOpen) {
                if (wp == VK_ESCAPE) {
                    g_helpOpen = false;
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (wp == VK_F11) {
                    ToggleFullscreen();
                }
                return 0;
            }
            if (g_pomoInfoOpen) {
                if (wp == VK_ESCAPE) {
                    g_pomoInfoOpen = false;
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (wp == VK_F11) {
                    ToggleFullscreen();
                }
                return 0;
            }
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            if (g_mode == MODE_POMODORO && !ctrl) {
                if (wp >= '0' && wp <= '9') { PomoTypeDigit((int)wp - '0'); return 0; }
                if (wp >= VK_NUMPAD0 && wp <= VK_NUMPAD9) {
                    PomoTypeDigit((int)wp - VK_NUMPAD0);
                    return 0;
                }
                switch (wp) {
                    case VK_TAB:
                    case VK_LEFT:
                    case VK_RIGHT:
                        g_pomoSelectedField = (g_pomoSelectedField + 1) % 2;
                        g_pomoFieldFresh = true;
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    case VK_UP: PomoAdjustField(1); return 0;
                    case VK_DOWN: PomoAdjustField(-1); return 0;
                    case VK_RETURN: ToggleStartPause(); return 0;
                    case 'N': PomoSkip(); return 0;
                }
            }
            if (g_mode == MODE_TIMER && !ctrl) {
                if (wp >= '0' && wp <= '9') { TypeDigit((int)wp - '0'); return 0; }
                if (wp >= VK_NUMPAD0 && wp <= VK_NUMPAD9) {
                    TypeDigit((int)wp - VK_NUMPAD0);
                    return 0;
                }
                switch (wp) {
                    case VK_TAB:
                        g_selectedField = (g_selectedField + 1) % 3;
                        g_fieldFresh = true;
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    case VK_LEFT:
                        g_selectedField = (g_selectedField + 2) % 3;
                        g_fieldFresh = true;
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    case VK_RIGHT:
                        g_selectedField = (g_selectedField + 1) % 3;
                        g_fieldFresh = true;
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    case VK_UP: AdjustField(1); return 0;
                    case VK_DOWN: AdjustField(-1); return 0;
                    case VK_RETURN: ToggleStartPause(); return 0;
                }
            }
            switch (wp) {
                case VK_SPACE: ToggleStartPause(); break;
                case 'L': if (g_mode == MODE_STOPWATCH) AddLap(); break;
                case 'R': Restart(); break;
                case 'T': DoButton(BTN_THEME); break;
                case 'M': if (!ctrl) ToggleMini(); break;
                case VK_F11: ToggleFullscreen(); break;
                case VK_ESCAPE:
                    if (g_mini) ExitMini();
                    else if (g_fullscreen) ToggleFullscreen();
                    break;
                case VK_DELETE:
                    if (g_mode != MODE_STOPWATCH || ElapsedMs() >= 10)
                        ResetAll();
                    break;
                case 'C': if (ctrl) CopyTime(); break;
            }
            return 0;
        }
        case WM_NCCALCSIZE:

            if (wp) {
                if (IsZoomed(hwnd)) {
                    NCCALCSIZE_PARAMS* p = (NCCALCSIZE_PARAMS*)lp;
                    int fx = GetSystemMetrics(SM_CXFRAME) +
                             GetSystemMetrics(SM_CXPADDEDBORDER);
                    int fy = GetSystemMetrics(SM_CYFRAME) +
                             GetSystemMetrics(SM_CXPADDEDBORDER);
                    p->rgrc[0].left += fx; p->rgrc[0].right -= fx;
                    p->rgrc[0].top += fy; p->rgrc[0].bottom -= fy;
                }
                return 0;
            }
            break;
        case WM_NCACTIVATE:
            return TRUE;
        case WM_NCHITTEST: {
            if (g_fullscreen) return HTCLIENT;
            POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(hwnd, &pt);
            RECT rc; GetClientRect(hwnd, &rc);
            if (g_mini) {
                Layout L = ComputeLayout((float)rc.right,
                                         (float)rc.bottom);
                if (HitButton(L, (float)pt.x, (float)pt.y) != BTN_NONE)
                    return HTCLIENT;
                return HTCAPTION;
            }

            if (pt.y < 48 * g_scale) {
                Layout L = ComputeLayout((float)rc.right, (float)rc.bottom);
                if (HitButton(L, (float)pt.x, (float)pt.y) != BTN_NONE)
                    return HTCLIENT;
            }

            if (!IsZoomed(hwnd)) {
                int edge = (int)(10 * g_baseScale);
                bool left = pt.x < edge, right = pt.x >= rc.right - edge;
                bool top = pt.y < edge, bottom = pt.y >= rc.bottom - edge;
                if (top && left) return HTTOPLEFT;
                if (top && right) return HTTOPRIGHT;
                if (bottom && left) return HTBOTTOMLEFT;
                if (bottom && right) return HTBOTTOMRIGHT;
                if (left) return HTLEFT;
                if (right) return HTRIGHT;
                if (top) return HTTOP;
                if (bottom) return HTBOTTOM;
            }

            if (pt.y < 48 * g_scale) return HTCAPTION;
            return HTCLIENT;
        }
        case WM_NCLBUTTONDBLCLK:
            if (g_mini) ExitMini();
            else ToggleFullscreen();
            return 0;
        case WM_SYSCOMMAND:
            if (g_mini && ((wp & 0xFFF0) == SC_MAXIMIZE ||
                           (wp & 0xFFF0) == SC_SIZE))
                return 0;
            break;
        case WM_GETMINMAXINFO: {
            MINMAXINFO* mmi = (MINMAXINFO*)lp;
            if (g_mini) {
                mmi->ptMinTrackSize.x = (LONG)(320 * g_baseScale + 0.5f);
                mmi->ptMinTrackSize.y = (LONG)(180 * g_baseScale + 0.5f);
                mmi->ptMaxTrackSize.x = mmi->ptMinTrackSize.x;
                mmi->ptMaxTrackSize.y = mmi->ptMinTrackSize.y;
                return 0;
            }
            mmi->ptMinTrackSize.x = (LONG)(380 * g_baseScale);
            mmi->ptMinTrackSize.y = (LONG)(560 * g_baseScale);
            return 0;
        }
        case WM_SIZE:
            UpdateEffectiveScale(LOWORD(lp), HIWORD(lp));
            SessChartTipClear();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_EXITSIZEMOVE:
            SaveState();
            return 0;
        case WM_DPICHANGED: {
            g_baseScale = HIWORD(wp) / 96.0f;
            RECT* suggested = (RECT*)lp;
            if (g_mini) {
                int miniW = (int)(320 * g_baseScale + 0.5f);
                int miniH = (int)(180 * g_baseScale + 0.5f);
                UpdateEffectiveScale(miniW, miniH);
                SetWindowPos(hwnd, nullptr, suggested->left,
                             suggested->top, miniW, miniH,
                             SWP_NOZORDER | SWP_NOACTIVATE);
            } else {
                UpdateEffectiveScale(suggested->right - suggested->left,
                                     suggested->bottom - suggested->top);
                SetWindowPos(hwnd, nullptr, suggested->left,
                             suggested->top,
                             suggested->right - suggested->left,
                             suggested->bottom - suggested->top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE && g_langOpen) {
                g_langOpen = false;
                g_langHover = -1;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_CLOSE:
            StopAlarmSound();
            SaveState();
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            KillTimer(hwnd, 1);
            KillTimer(hwnd, 4);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int) {

    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\StudyTimerFelipeMutex");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(L"StudyTimerFelipeClass", nullptr);
        if (existing) {
            ShowWindow(existing, SW_RESTORE);
            SetForegroundWindow(existing);
        }
        return 0;
    }

    LoadState();

    GdiplusStartupInput gdiInput;
    ULONG_PTR gdiToken;
    GdiplusStartup(&gdiToken, &gdiInput, nullptr);
    LoadEmbeddedFonts();

    WNDCLASSW wc = {};
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DROPSHADOW | CS_DBLCLKS;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"StudyTimerFelipeClass";
    RegisterClassW(&wc);

    {
        HDC dc = GetDC(nullptr);
        g_scale = GetDeviceCaps(dc, LOGPIXELSX) / 96.0f;
        ReleaseDC(nullptr, dc);
        if (g_scale <= 0) g_scale = 1.0f;
        g_baseScale = g_scale;
    }

    RECT work = {0, 0, GetSystemMetrics(SM_CXSCREEN),
                 GetSystemMetrics(SM_CYSCREEN)};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int workW = work.right - work.left, workH = work.bottom - work.top;

    int winW = std::min((int)(workW * 0.75f), (int)(1100 * g_scale));
    int winH = std::min((int)(workH * 0.85f), (int)(920 * g_scale));
    winW = std::max(winW, std::min((int)(380 * g_scale), workW));
    winH = std::max(winH, std::min((int)(560 * g_scale), workH));
    winW = std::min(winW, workW);
    winH = std::min(winH, workH);
    int winX = work.left + (workW - winW) / 2;
    int winY = work.top + (workH - winH) / 2;
    if (g_hasSavedRect) {
        RECT virt = {GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN),
                     GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN),
                     GetSystemMetrics(SM_YVIRTUALSCREEN) + GetSystemMetrics(SM_CYVIRTUALSCREEN)};
        RECT inter;
        if (IntersectRect(&inter, &g_savedRect, &virt)) {
            winX = g_savedRect.left;
            winY = g_savedRect.top;
            winW = std::max((int)(g_savedRect.right - g_savedRect.left), (int)(380 * g_scale));
            winH = std::max((int)(g_savedRect.bottom - g_savedRect.top), (int)(560 * g_scale));
        }
    }

    g_hwnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, L"Study Timer",
                             WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX |
                                 WS_MAXIMIZEBOX | WS_SYSMENU,
                             winX, winY, winW, winH,
                             nullptr, nullptr, hInst, nullptr);
    if (!g_hwnd) return 1;

    {
        int corner = 2;
        DwmSetWindowAttribute(g_hwnd, 33  ,
                              &corner, sizeof(corner));
    }

    ShowWindow(g_hwnd, SW_SHOWNORMAL);
    UpdateWindow(g_hwnd);
    SetFocus(g_hwnd);
    UpdateWindowTitle();
    RefreshTimer();
    if (TimerExpiredWhileClosed) FinishTimer();

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_memBmp) { SelectObject(g_memDC, g_memOld); DeleteObject(g_memBmp); }
    if (g_memDC) DeleteDC(g_memDC);
    GdiplusShutdown(gdiToken);
    if (mutex) CloseHandle(mutex);
    return 0;
}
