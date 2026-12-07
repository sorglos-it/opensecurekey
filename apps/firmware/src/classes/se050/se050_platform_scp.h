/* Die Umschaltung, die der Erstlauf zum Probieren braucht.
 *
 * osk_commission_backend_t.probe ist in include/osk_commission.h so
 * beschrieben: "Im Geraet setzt das die Platinenschicht um, indem sie den
 * Satz in den Haken osk_se050_platform_scp_keys() legt und
 * osk_se050_open() aufruft." Genau diese Umschaltung steht hier. Ohne sie
 * ist der beschriebene Ablauf nicht umsetzbar - der Haken liefert sonst
 * immer nur den Satz, der schon gilt, und der Erstlauf koennte nie
 * feststellen, ob ein ANDERER Satz angenommen wird.
 *
 * Eigener Kopf und nicht in se050_platform.h: dort stehen die drei Haken,
 * die der TREIBER ruft. Dieser hier wird vom ERSTLAUF gerufen. Zwei
 * Aufrufer, zwei Verträge - in einen Kopf geworfen liest sich das wie
 * eine Treiberfunktion, und dann ruft sie eines Tages der Treiber.
 *
 * Umsetzung: se050_platform_nrf.c (nur im Geraetebau).
 */
#ifndef SE050_PLATFORM_SCP_H
#define SE050_PLATFORM_SCP_H

#include "osk_se050.h"

/* Den Satz hinlegen, den osk_se050_platform_scp_keys() ab jetzt ausgibt.
 *
 * `keys` NULL hebt die Umschaltung auf; danach gilt wieder, was der
 * Erstlauf als gueltigen Satz fuehrt.
 *
 * Der Zeiger wird NICHT kopiert - er muss gelten, bis die Umschaltung
 * aufgehoben ist. Der Erstlauf haelt den Satz waehrend der Probe ohnehin
 * auf seinem Stapel; eine zweite Kopie waere ein zweiter Ort, an dem ein
 * Schluessel liegt, und davon soll es so wenige wie moeglich geben.
 *
 * NICHT MEHRFADENFEST, und das ist Absicht: es gibt genau einen Zeiger.
 * Zwei Faeden, die gleichzeitig den Chip einrichten, waeren der Fehler -
 * nicht die fehlende Sperre hier. */
void osk_se050_platform_scp_probe(const osk_scp_keyset_t *keys);

#endif
