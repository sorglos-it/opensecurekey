/* Die Buchfuehrung der sieben Transporte: wer bearbeitet welchen, und
 * welcher ist eingeschaltet.
 *
 * Bis zum 03.11.2026 war das einer der sechs Namen, an denen das Binden
 * eines Geraeteabbilds abbrach (src/messbau.c). Der Platzhalter dort gab
 * auf beide Funktionen OSK_OK zurueck, ohne sich etwas zu merken - damit
 * war jede Anmeldung erfolgreich, auch eine widerspruechliche.
 *
 * WAS DIESE SCHICHT NICHT TUT, und zwar ausdruecklich: sie nimmt keine
 * Anfrage an und gibt keine weiter. Die Transporte rufen ihren Bearbeiter
 * heute selbst auf - usb_hid.c kennt osk_ctap_handle, weil es ihn hier
 * ANMELDET und gleich danach direkt benutzt. Eine Weitergabe hier waere
 * ein zweiter Weg zum selben Bearbeiter, und zwei Wege zu derselben Stelle
 * sind in diesem Projekt schon mehrfach auseinandergelaufen.
 *
 * WOZU DIE TABELLE DANN GUT IST: Sie faengt vier Faelle, die der
 * Platzhalter alle als "ok" gemeldet hat.
 *   - ein Transport, den es nicht gibt (Wert ausserhalb von osk_link_t)
 *   - ein Bearbeiter, der NULL ist
 *   - ein Transport, der ZWEIMAL mit VERSCHIEDENEN Bearbeitern angemeldet
 *     wird: dann ist nicht mehr entscheidbar, welcher gilt, und das ist
 *     ein Fehler im Aufbau, kein Betriebszustand
 *   - ein Einschalten ohne Bearbeiter dahinter: eine Schnittstelle, die
 *     sich am Rechner anmeldet und auf jede Anfrage schweigt, ist
 *     schlimmer als eine, die gar nicht da ist
 *
 * OFFEN, und es steht hier, damit es nicht als eingebaut gilt: den
 * Einschaltzustand liest heute NIEMAND. Er wird gesetzt (usb_msc.c tut
 * das) und nicht abgefragt, weil die Ereignisschleife auf der
 * Zephyr-Seite noch nicht geschrieben ist. Sobald sie da ist, fragt sie
 * hier, statt sich einen zweiten Zustand zu halten - dafuer gibt es
 * osk_transport_lookup() weiter unten.
 */

#include <stddef.h>

#include "osk_transport.h"

/* Ein Platz je Transport. Die Groesse kommt aus dem Aufzaehlungstyp und
 * nicht aus einer Zahl: wer osk_link_t erweitert, erweitert die Tabelle
 * mit. OSK_LINK_BLE ist der letzte Wert in osk_transport.h. */
#define OSK_LINK_COUNT ((size_t)OSK_LINK_BLE + 1u)

struct slot {
	osk_handler_fn handler;
	bool enabled;
};

static struct slot g_slots[OSK_LINK_COUNT];

/* Ein Wert aus osk_link_t - oder eben nicht. Ein Aufzaehlungstyp in C
 * schuetzt davor nicht: jede Zahl passt hinein. */
static bool link_ok(osk_link_t link)
{
	return (size_t)link < OSK_LINK_COUNT;
}

osk_result_t osk_transport_register(osk_link_t link, osk_handler_fn handler)
{
	if (!link_ok(link) || handler == NULL) {
		return OSK_ERR_ARG;
	}

	/* Zweimal derselbe Bearbeiter ist in Ordnung: usb_hid.c meldet sich
	 * in osk_hid_init() an, und das darf nach einem Neustart des
	 * Transports noch einmal laufen. Zweimal ein VERSCHIEDENER ist es
	 * nicht - dann haben zwei Teile denselben Transport fuer sich
	 * beansprucht, und welcher gewinnt, haengt an der Startreihenfolge. */
	if (g_slots[link].handler != NULL && g_slots[link].handler != handler) {
		return OSK_ERR_EXISTS;
	}

	g_slots[link].handler = handler;
	return OSK_OK;
}

osk_result_t osk_transport_enable(osk_link_t link, bool on)
{
	if (!link_ok(link)) {
		return OSK_ERR_ARG;
	}

	/* Ausschalten geht immer - auch was nie angemeldet war, darf aus
	 * sein. Einschalten braucht jemanden dahinter. */
	if (on && g_slots[link].handler == NULL) {
		return OSK_ERR_NOT_FOUND;
	}

	g_slots[link].enabled = on;
	return OSK_OK;
}

osk_result_t osk_transport_lookup(osk_link_t link, osk_handler_fn *handler_out, bool *enabled_out)
{
	if (!link_ok(link)) {
		return OSK_ERR_ARG;
	}
	if (g_slots[link].handler == NULL) {
		return OSK_ERR_NOT_FOUND;
	}

	/* Beide Ausgaben sind einzeln weglassbar: die Ereignisschleife will
	 * den Bearbeiter, eine Statusanzeige nur den Einschaltzustand. */
	if (handler_out != NULL) {
		*handler_out = g_slots[link].handler;
	}
	if (enabled_out != NULL) {
		*enabled_out = g_slots[link].enabled;
	}
	return OSK_OK;
}
