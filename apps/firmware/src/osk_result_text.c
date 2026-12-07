/* Klartext zu jedem Rueckgabewert. Gehoert keinem Teil, sondern allen -
 * genau wie osk_mem.c, und aus demselben Grund (include/osk_mem.h sagt ihn).
 *
 * WOFUER: Der Durchlauf in src/main.c schreibt bei jedem Teil, was er
 * gemeldet hat. Ohne diese Datei stand dort eine Zahl, und eine Zahl im
 * Protokoll muss man nachschlagen - beim ersten Lauf am Brett ist genau das
 * der Satz, den man lesen will.
 *
 * WARUM EIN switch UND KEINE TABELLE: Eine Tabelle, die nach dem Zahlenwert
 * zugreift, laeuft still ins Leere, sobald jemand einen Wert einschiebt -
 * sie liefert dann den Text des Nachbarn. Beim switch ueber den Aufzaehlungs-
 * typ warnt der Uebersetzer (-Wall schaltet -Wswitch ein), wenn ein Wert
 * keinen Zweig hat. Der Preis ist, dass diese Datei bei jedem neuen Wert
 * angefasst werden muss. Das ist der Zweck.
 *
 * KEINE UEBERSETZUNG: Diese Texte gehen ins Entwicklerprotokoll, nicht auf
 * die Anzeige. Was der Nutzer liest, laeuft ueber die Sprachschluessel in
 * lang/ (osk_ui_status). Beides zu mischen hiesse, dieselbe Aussage an zwei
 * Stellen zu pflegen.
 *
 * Ohne Umlaute, wie im ganzen Baum: das Protokoll laeuft ueber eine
 * serielle Leitung, und was dort ankommt, haengt am Programm am anderen
 * Ende. "ae" kommt ueberall an.
 */

#include "osk_result.h"

const char *osk_result_text(osk_result_t r)
{
	switch (r) {
	case OSK_OK:
		return "ok";
	case OSK_ERR_ARG:
		return "Aufrufparameter unbrauchbar";
	case OSK_ERR_IO:
		return "Leitung, Bus oder Transport gestoert";
	case OSK_ERR_TIMEOUT:
		return "Zeit abgelaufen";
	case OSK_ERR_DENIED:
		return "Freigabe fehlt: PIN, Finger oder Taster";
	case OSK_ERR_LOCKED:
		return "Geraet gesperrt, zu viele Fehlversuche";
	case OSK_ERR_NOT_FOUND:
		return "nicht gefunden";
	case OSK_ERR_EXISTS:
		return "gibt es schon";
	case OSK_ERR_FULL:
		return "Speicher erschoepft";
	case OSK_ERR_FORMAT:
		return "Daten passen nicht zum erwarteten Aufbau";
	case OSK_ERR_UNSUPPORTED:
		return "nicht eingebaut";
	case OSK_ERR_INTERNAL:
		return "innerer Fehler";
	case OSK_ERR_ROLLBACK:
		/* Nicht "kaputt": die Daten sind in sich gueltig und nur alt.
		 * Wer das mit OSK_ERR_FORMAT zusammenwirft, meldet einen
		 * kaputten Tresor, wo ein Angriff vorliegt (osk_result.h). */
		return "zurueckgespielter Zustand - der Flash ist aelter als der Chip";
	}

	/* Kein default: im switch, damit der Uebersetzer einen fehlenden
	 * Zweig meldet. Hierher kommt nur ein Wert, der gar nicht im
	 * Aufzaehlungstyp steht - etwa aus einem kaputten Speicher.
	 *
	 * Die Zahl wird dabei NICHT genannt, und das ist Absicht: dafuer
	 * braeuchte es einen Puffer, den sich alle Aufrufer teilen, und
	 * damit zwei Faeden, die sich gegenseitig den Text ueberschreiben.
	 * Wer die Zahl sehen will, bekommt sie an der Aufrufstelle - dort
	 * ist sie noch da. */
	return "unbekannter Rueckgabewert";
}
