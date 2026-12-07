/* Die Platinenschicht des SE050-Treibers auf dem nRF52840: I2C-Bus,
 * SCP03-Schluessel, Kennung des Anmeldeobjekts.
 *
 * Bis zum 03.11.2026 waren diese drei Namen das, woran das Binden eines
 * Geraeteabbilds abbrach - und zwar mit Absicht. se050_platform.h sagt es
 * so: "Es gibt absichtlich keine Vorgabe-Umsetzung: fehlt sie, bricht das
 * Binden - und nicht erst der Betrieb mit einem Schluessel aus Nullen."
 *
 * DIESE DATEI HEBT DIESE SCHRANKE NICHT AUF. Sie erfuellt sie: der
 * Bus ist echt, und die Schluessel kommen aus dem Erstlauf - oder es gibt
 * keine. Was hier NICHT steht, ist ein eingebauter Schluessel, auch kein
 * Platzhalter, auch keine Null. Fehlt der Erstlauf, meldet der Haken den
 * Fehler des Erstlaufs weiter, und osk_se050_open() scheitert. Das ist
 * der richtige Ausgang, nicht der bedauerliche.
 *
 * WAS AM BRETT NOCH NICHT GEPRUEFT IST: alles hier. Uebersetzt und
 * gebunden, nie gelaufen - Stufe 3 von 4 (docs/plan.md, Abschnitt 8).
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "osk_result.h"

#ifdef OSK_TARGET_DEVICE

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/kernel.h>

#include "osk_commission.h"
#include "osk_mem.h"
#include "se050_platform.h"
#include "se050_platform_scp.h"

/* --- Wo der Chip haengt ---------------------------------------------------
 *
 * Aus dem Baum, nicht aus Zahlen in dieser Datei: Busknoten und Adresse
 * stehen in boards/nrf52840dk_nrf52840.overlay, und zwar genau einmal.
 *
 * Auf dem Entwicklungsbrett ist das i2c0, und dessen Beine sind
 * SDA = P0.26 und SCL = P0.27 (nrf52840dk_nrf52840-pinctrl.dtsi,
 * i2c0_default). Das ist dieselbe Belegung, die der Verdrahtungsplan
 * nennt (docs/teststand-verdrahtung.md) - zwei Quellen, die unabhaengig
 * voneinander dasselbe sagen. Wer die Beine aendert, aendert den Baum,
 * nicht diese Datei. */
#define OSK_SE051_NODE DT_NODELABEL(se051)

#if !DT_NODE_HAS_STATUS(OSK_SE051_NODE, okay)
#error "Im Baum fehlt der Knoten se051 (boards/<brett>.overlay)"
#endif

static const struct device *const g_i2c = DEVICE_DT_GET(DT_BUS(OSK_SE051_NODE));
#define OSK_SE051_ADDR ((uint16_t)DT_REG_ADDR(OSK_SE051_NODE))

/* --- Der Bus ------------------------------------------------------------- */

static int bus_write(osk_se050_bus_t *self, const uint8_t *data, size_t len)
{
	(void)self;

	if (data == NULL || len == 0u) {
		/* len == 0 faengt schon der Treiber ab. Hier steht es noch
		 * einmal, weil die Folge so teuer ist: ein Rahmen, der nur
		 * die Adresse traegt, laesst den SE050 die Taktleitung
		 * dauerhaft halten (Erratasheet I2C.2), und dann hilft nur
		 * Stromabwurf - den das Brett nicht kann (siehe unten). */
		return OSK_BUS_ARG;
	}

	if (i2c_write(g_i2c, data, len, OSK_SE051_ADDR) != 0) {
		return OSK_BUS_IO;
	}
	return 0;
}

static int bus_read(osk_se050_bus_t *self, uint8_t *data, size_t len)
{
	(void)self;

	if (data == NULL || len == 0u) {
		return OSK_BUS_ARG;
	}

	if (i2c_read(g_i2c, data, len, OSK_SE051_ADDR) != 0) {
		/* HIER LIEGT EINE GRENZE, UND SIE IST ECHT:
		 *
		 * Der SE050 sagt "ich rechne noch", indem er die Adresse
		 * nicht bestaetigt (NACK) - AN12413 nennt das als normalen
		 * Zustand, auf den der Wirt erneut fragt. Eine gerissene
		 * Leitung oder ein fehlender Chip sehen auf dem Bus GENAU
		 * GLEICH aus, und der Treiber des nRF52840 meldet beide als
		 * ein und denselben Fehler. Zwischen "noch nicht fertig" und
		 * "gar nicht da" kann diese Stelle also NICHT unterscheiden.
		 *
		 * Darum OSK_BUS_AGAIN und nicht OSK_BUS_IO: wir melden den
		 * harmlosen der beiden Faelle und lassen die Zeitschranke im
		 * Treiber entscheiden. Folge, und die gehoert aufgeschrieben:
		 * ein nicht angeschlossener Chip laeuft nicht in einen
		 * Busfehler, sondern in einen Zeitablauf. Wer am Brett
		 * OSK_ERR_TIMEOUT sieht, hat womoeglich gar keinen Chip -
		 * nicht einen langsamen.
		 *
		 * Das ist keine Annahme ueber die Hardware, sondern eine
		 * ueber das, was der Treiber uns sagen kann. Am Brett zu
		 * pruefen: ob ein fehlender Chip wirklich als Zeitablauf
		 * ankommt und nicht als etwas Drittes. */
		return OSK_BUS_AGAIN;
	}

	/* i2c_read liest genau len Byte oder gar nichts - eine Teilmenge
	 * gibt es auf diesem Bus nicht. Der Vertrag erlaubt "bis zu len";
	 * hier sind es immer alle. */
	return (int)len;
}

static void bus_wait_ms(osk_se050_bus_t *self, uint32_t ms)
{
	(void)self;
	k_msleep((int32_t)ms);
}

static uint32_t bus_now_ms(osk_se050_bus_t *self)
{
	(void)self;
	/* 32 Bit laufen nach rund 49 Tagen ueber. Der Vertrag verlangt, dass
	 * nur Differenzen gerechnet werden (se050_bus.h) - dann ist der
	 * Ueberlauf folgenlos. */
	return k_uptime_get_32();
}

/* power_cycle bleibt NULL, und das ist eine Entscheidung, keine Luecke.
 *
 * Der Haken soll den Baustein hart aus- und einschalten (ENA-Bein). Das
 * Entwicklungsbrett kann das nicht: es versorgt den Click-Aufsatz fest aus
 * VDD. Der Verdrahtungsplan fuehrt eine Leitung RST auf P1.02, und es
 * LIEGT NAHE, dass sie am ENA des SE051 haengt - aber "liegt nahe" ist
 * keine Messung. Waere sie etwas anderes, haelt dieser Haken den Chip
 * dauerhaft im Ruhezustand, und das sieht aus wie ein defekter Chip.
 *
 * Darum die sicherere Variante: ohne Haken meldet der Treiber einen
 * haengenden Bus nur, statt ihn falsch zu reparieren (se050_bus.h sagt
 * genau das). Sobald am Brett gemessen ist, was P1.02 wirklich schaltet,
 * kommt der Haken dazu. */
static osk_se050_bus_t g_bus = {
	.write = bus_write,
	.read = bus_read,
	.wait_ms = bus_wait_ms,
	.now_ms = bus_now_ms,
	.power_cycle = NULL,
	.ctx = NULL,
};

osk_result_t osk_se050_platform_bus(osk_se050_bus_t **bus_out)
{
	if (bus_out == NULL) {
		return OSK_ERR_ARG;
	}
	*bus_out = NULL;

	if (!device_is_ready(g_i2c)) {
		/* Nicht OSK_ERR_INTERNAL: der Bustreiber ist ein Teil des
		 * Geraets wie eine Leitung auch, und sein Ausfall ist ein
		 * E/A-Fehler. */
		return OSK_ERR_IO;
	}

	/* Der Zeiger muss die ganze Laufzeit gelten, und der Treiber gibt
	 * ihn nicht frei (se050_platform.h) - darum eine feste Variable und
	 * nichts Angefordertes. */
	*bus_out = &g_bus;
	return OSK_OK;
}

/* --- Die Schluessel des Geraetekanals -------------------------------------
 *
 * Woher sie kommen: aus dem Erstlauf, nicht aus dieser Datei.
 * osk_commission_active_keys() liest den Zettel und sagt, welcher Satz
 * jetzt gilt; meldet er OSK_ERR_NOT_FOUND, steht das Geraet noch im
 * Werkszustand, und dann gelten die Werksschluessel - die die
 * Platinenschicht des Erstlaufs liefert und die absichtlich nirgends im
 * Repo stehen (docs/se050.md).
 *
 * In KEINEM Fall entsteht hier ein Schluessel, und in keinem Fall bleibt
 * einer aus Nullen stehen: jeder Weg endet entweder in einem Satz aus dem
 * Erstlauf oder in einem Fehler. */

/* Der Haken fuer die Probe des Erstlaufs. osk_commission_backend_t.probe
 * ist beschrieben als "den Satz in den Haken osk_se050_platform_scp_keys()
 * legen und osk_se050_open() rufen" (osk_commission.h) - ohne diese
 * Umschaltung ist dieser Ablauf nicht umsetzbar.
 *
 * Es ist bewusst kein Vorrat, sondern genau ein Zeiger: der Erstlauf
 * probiert einen Satz, fragt den Chip, und hebt die Umschaltung wieder
 * auf. Zwei gleichzeitig gaebe es nur, wenn zwei Faeden den Chip
 * einrichten, und das darf nicht sein. */
static const osk_scp_keyset_t *g_probe;

void osk_se050_platform_scp_probe(const osk_scp_keyset_t *keys)
{
	g_probe = keys;
}

/* Zwei Typen, dieselbe Sache: osk_scp_keyset_t gehoert dem Treibervertrag
 * (include/osk_se050.h), osk_scp03_static_keys_t der SCP03-Rechnung
 * (se050_scp03.h). Beide tragen enc, mac, dek. Kopiert wird Feld fuer
 * Feld und nicht am Stueck - zwei Strukturen, die heute gleich aussehen,
 * sind morgen verschieden angeordnet, und dann faellt es keinem auf.
 *
 * Dass die Laengen gleich sind, prueft der Uebersetzer: zwei Namen fuer
 * 16 Byte sind genau das Muster, das in diesem Projekt schon zwoelfmal
 * auseinandergelaufen ist. */
BUILD_ASSERT(sizeof(((osk_scp_keyset_t *)0)->enc) == sizeof(((osk_scp03_static_keys_t *)0)->enc),
	     "enc: osk_scp_keyset_t und osk_scp03_static_keys_t sind verschieden lang");
BUILD_ASSERT(sizeof(((osk_scp_keyset_t *)0)->mac) == sizeof(((osk_scp03_static_keys_t *)0)->mac),
	     "mac: osk_scp_keyset_t und osk_scp03_static_keys_t sind verschieden lang");
BUILD_ASSERT(sizeof(((osk_scp_keyset_t *)0)->dek) == sizeof(((osk_scp03_static_keys_t *)0)->dek),
	     "dek: osk_scp_keyset_t und osk_scp03_static_keys_t sind verschieden lang");

static void keyset_to_static(const osk_scp_keyset_t *in, osk_scp03_static_keys_t *out)
{
	memcpy(out->enc, in->enc, sizeof(out->enc));
	memcpy(out->mac, in->mac, sizeof(out->mac));
	memcpy(out->dek, in->dek, sizeof(out->dek));
}

osk_result_t osk_se050_platform_scp_keys(osk_scp03_static_keys_t *keys_out)
{
	const osk_commission_backend_t *be = NULL;
	osk_scp_keyset_t keys;
	osk_result_t r;

	if (keys_out == NULL) {
		return OSK_ERR_ARG;
	}

	/* Probe des Erstlaufs: er hat einen Satz hingelegt und will wissen,
	 * ob der Chip ihn annimmt. Dann wird nicht nachgefragt, woher er
	 * kommt - er IST die Frage. */
	if (g_probe != NULL) {
		keyset_to_static(g_probe, keys_out);
		return OSK_OK;
	}

	r = osk_commission_platform_backend(&be);
	if (r != OSK_OK) {
		/* Heute der Normalfall: se050_commission_platform.c ist noch
		 * ein Platzhalter und meldet OSK_ERR_UNSUPPORTED. Der Fehler
		 * wird WEITERGEREICHT und nicht in einen Schluessel
		 * uebersetzt. */
		return r;
	}
	if (be == NULL) {
		return OSK_ERR_INTERNAL;
	}

	memset(&keys, 0, sizeof(keys));

	r = osk_commission_active_keys(be, OSK_SCP_SET_MAIN, &keys);
	if (r == OSK_ERR_NOT_FOUND) {
		/* Noch kein Tausch: es gilt der Werkssatz. Dass er
		 * oeffentlich bekannt ist, ist der Grund fuer den Erstlauf -
		 * und solange der nicht gelaufen ist, ist es die Wahrheit
		 * ueber dieses Geraet. Verschweigen wuerde es nicht besser
		 * machen; main.c meldet den Zustand sichtbar. */
		if (be->factory_keys == NULL) {
			/* Ein Erstlauf-Haken ohne Werksschluessel kann den
			 * Werkskanal nicht oeffnen. Nicht OSK_ERR_NOT_FOUND
			 * weitergeben: das hiesse "kein Satz eingerichtet",
			 * und hier fehlt die Auskunft, nicht der Satz. */
			osk_wipe(&keys, sizeof(keys));
			return OSK_ERR_UNSUPPORTED;
		}
		r = be->factory_keys(OSK_SCP_SET_MAIN, &keys);
	}
	if (r != OSK_OK) {
		osk_wipe(&keys, sizeof(keys));
		return r;
	}

	keyset_to_static(&keys, keys_out);
	/* Die Zwischenkopie geht sofort weg. Die Kopie beim Aufrufer loescht
	 * der Treiber nach dem Kanalaufbau (se050_platform.h). */
	osk_wipe(&keys, sizeof(keys));
	return OSK_OK;
}

/* --- Die Kennung des Anmeldeobjekts --------------------------------------
 *
 * Eine AESKey-Sitzung laeuft beim SE050 immer gegen ein benanntes Objekt
 * (AN12413 3.6.3.2); einen namenlosen Kanal gibt es nicht.
 *
 * GESETZT, NICHT GEMESSEN - dieselbe Kennzeichnung wie bei usb_center_tol
 * in cad/parameters.csv, und aus demselben Grund: die Zahl ist gewaehlt,
 * nicht hergeleitet. Gewaehlt wurde 0x4F534B01, das sind die Buchstaben
 * "OSK" und eine 1. So ist sie in einem Speicherabzug wiederzuerkennen,
 * und die 1 laesst Platz fuer weitere Objekte derselben Familie.
 *
 * Der Bereich ist frei: AN12413 ueberlaesst dem Anwender 0x00000001 bis
 * 0x7FFFFFFE, NXP haelt sich 0x7FFFFFxx und alles ab 0xF0000000. Weder
 * 0x00000000 noch 0xFFFFFFFF, die beide als "ungueltig" gelten.
 *
 * WAS SIE HEUTE WERT IST: Das Objekt entsteht beim Erstlauf, und der ist
 * ein Platzhalter. Auf einem Chip hat es noch nie jemand angelegt. Am
 * Brett wird der Chip also antworten, dass er dieses Objekt nicht kennt -
 * und das ist eine klare, lesbare Auskunft und kein stiller Fehlschlag.
 * Wer den Erstlauf baut, muss GENAU DIESE Kennung anlegen; sie steht
 * darum hier und an keiner zweiten Stelle. */
#define OSK_SE051_CHANNEL_OBJ 0x4F534B01u

osk_result_t osk_se050_platform_channel_obj(uint32_t *obj_id_out)
{
	if (obj_id_out == NULL) {
		return OSK_ERR_ARG;
	}
	*obj_id_out = OSK_SE051_CHANNEL_OBJ;
	return OSK_OK;
}

#endif /* OSK_TARGET_DEVICE */
