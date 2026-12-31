# ChronoTimer

*single-header - zero dependencies - no allocations - C++98 - host-tested with a fake clock - honest limits*

[English](README.md) | **Slovenčina**

[![CI](https://github.com/Majrooo/ChronoTimer/actions/workflows/ci.yml/badge.svg)](https://github.com/Majrooo/ChronoTimer/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![PlatformIO Registry](https://badges.registry.platformio.org/packages/majrooo/library/ChronoTimer.svg)](https://registry.platformio.org/libraries/majrooo/ChronoTimer)
[![Arduino Library Manager](https://img.shields.io/badge/Arduino%20Library%20Manager-ChronoTimer-00979D.svg)](https://www.arduino.cc/reference/en/libraries/chronotimer/)

Malé, rollover-safe `millis()` časovače pre Arduino a spol. — periodické časovače, jednorazové,
N-násobné série, debounce, klzavý rate limiter a stopky v jednej hlavičke, bez závislostí.

```cpp
#include <ChronoTimer.h>

ChronoTimer poll(50);                            // periodický, beží od štartu
ChronoTimer wait = ChronoTimer::once(2000);      // jednorazový
ChronoTimer blink = ChronoTimer::repeat(200, 5); // 5 odpálení a dosť

void loop() {
  if (poll.due())  { /* každých 50 ms */ }
  if (wait.due())  { /* raz po 2 s, potom sa zastaví */ }
  if (blink.due()) { /* 5×, potom sa zastaví */ }
}
```

## Prečo ďalšia timer knižnica?

* **Rollover-safe** — všetka aritmetika je 32-bitová bez znamienka
  (`(uint32_t)(now - start) >= period`), takže časovače fungujú aj keď sa `millis()` pretočí
  (približne každých 49,7 dňa). Žiadne pasce typu `if (millis() > deadline)`.
* **Neblokujúce, bez prekvapení** — `due()` sa re-armuje od *teraz*, takže oneskorený poll
  nikdy nevyprodukuje zhluk dobiehajúcich udalostí. `expired()` je ten istý test bez
  konzumovania udalosti.
* **Bez závislostí, bez alokácií, bez callbackov** — jedna hlavička, `inline` funkcie, ~16 bajtov
  RAM na časovač, 0 bajtov ak knižnicu nepoužívate. Prerušenia sa nikdy nezakazujú.
* **Kompletné** — periodický, jednorazový aj N-násobný režim, `pause()`/`resume()`, `trigger()`
  (odpáľ hneď), režim s pevnou frekvenciou, `setPeriod()` za behu, `elapsed()`/`remaining()`, plus
  `ChronoDebounce` (anti-repeat lockout), `ChronoRate<N>` (udalosti za klzavé okno) a
  `ChronoStopwatch`.
* **Testovateľné** — definuj `CHRONO_TIMER_USER_CLOCK` a poskytni `uint32_t chronoTimerMillis()`
  a celá testovacia sada beží na hostiteľskom počítači s falošnými hodinami.

## Ktorá pomôcka na čo?

| Potrebujem… | Použi | Poznámka |
|---|---|---|
| niečo každých N ms | `ChronoTimer` | `due()` raz za periódu, bez dobiehania |
| jednu oneskorenú udalosť | `ChronoTimer::once(ms)` | odpáli raz, potom sa zastaví |
| pevný počet udalostí | `ChronoTimer::repeat(ms, n)` | odpáli `n` krát, potom sa zastaví |
| periodickú úlohu spustiť hneď teraz | `ChronoTimer::trigger()` | najbližšie `due()` je `true`, perióda sa nemení |
| najviac jeden stisk za N ms (tlačidlá, IR) | `ChronoDebounce` | je to rate-limiter — kombinuj s detekciou hrany; na zákmit kontaktov použi Bounce2 |
| najviac N udalostí za časové okno (login, API limity) | `ChronoRate<N>` | klzavé počítadlo — pravidlo `N >= maxCount` |
| ako dlho niečo trvalo | `ChronoStopwatch` | start / stop / restart, sčíta aj cez zastavenia |

## Inštalácia

**Arduino IDE** — *Sketch → Include Library → Manage Libraries…*, vyhľadaj **ChronoTimer**.

**PlatformIO** — pridaj do `platformio.ini`:

```ini
lib_deps = majrooo/ChronoTimer@^1.0.0
```

**Ručne** — skopíruj `src/ChronoTimer.h` do projektu (to je celá knižnica).

## Použitie

### Periodický časovač

```cpp
ChronoTimer heartbeat(1000);   // perióda 1 s, počíta od vytvorenia

void loop() {
  if (heartbeat.due()) {
    toggleLed();
  }
}
```

### Jednorazový časovač

```cpp
ChronoTimer timeout;                       // zastavený

timeout.begin(5000, 1);                    // 1 odpálenie: raz po 5 s
if (timeout.due()) {
  Serial.println(F("timeout"));
}
```

`begin(5000, true)` stále znamená „jednorazovo“ — `true` sa prevedie na počet opakovaní `1`.

### N-krát a dosť

```cpp
ChronoTimer blink = ChronoTimer::repeat(200, 5);   // 5 odpálení, 200 ms od seba

void loop() {
  if (blink.due()) {           // true celkovo 5×
    toggleLed();
  }
  // po 5. odpálení je blink.isStopped() == true a due() ostáva false
  // blink.repeatsLeft() odpočítava 5 -> 0
}
```

Počet opakovaní je druhý parameter všade:

```cpp
ChronoTimer t(200, 5);        // 5 odpálení
t.begin(200, 0);              // 0 = navždy (default)
t.begin(200, 1);              // 1 = jednorazovo
```

`stop()` drží periódu aj počet: neskorší `start()` / `restart()` spustí celú sériu odznova.
`pause()` / `resume()` zmrazia len čas, počet sa nemení.

### Spustiť periodickú úlohu hneď (`trigger()`)

```cpp
ChronoTimer poll(1000);       // každú sekundu

poll.trigger();               // prvé due() odpáli okamžite

void loop() {
  if (poll.due()) {           // teraz, potom o 1000 ms, 2000 ms, ...
    doTheWork();
  }
}
```

`trigger()` nemení periódu — len spraví, že najbližšie `due()` vráti `true`. Zastavený časovač
`trigger()` spustí; pauznutý ostane pauznutý a je due hneď po `resume()`. V konečnej sérii sa
trigger počíta ako jedno z N odpálení. Armed stav je príznak, takže `setPeriod()` ho nezruší.

### Režim s pevnou frekvenciou (bez driftu)

```cpp
ChronoTimer clock(1000);
clock.setFixedRate(true);      // ostane na pôvodnej mriežke

// poll každých 7 ms: 3600 odpálení za hodinu (default režim: ~3596)
if (clock.due()) {
  advanceTheSecondHand();
}
```

Default režim sa re-armuje od okamihu, keď `due()` odpálilo, takže oneskorený poll fázu posunie
o pár ms (dokumentované „bez dobiehania"). S `setFixedRate(true)` štart ostáva na pôvodnej
mriežke: `start_ += period * (elapsed / period)` — priemerná frekvencia je presná, fáza sa drží a
zmeškané periódy sa stále nedobiehajú dávkou. Je to režim, nie stav (`begin()` / `start()` /
`stop()` ho držia), ignoruje sa pri perióde 0 ms a triggerované odpálenie mriežku pre-ukotví na
ten okamih.

### Pauza / pokračovanie a progres

```cpp
ChronoTimer t(10000);
t.pause();                    // zmrazí progres
uint32_t left = t.remaining();
t.resume();                   // pokračuje so zvyšným časom
uint32_t done = t.elapsed();
```

### Debounce (rate-limiter)

```cpp
ChronoDebounce debounce(50);   // najviac jedna udalosť za 50 ms
static bool wasDown = false;   // detekcia hrany: jedna udalosť na stisk

bool down = (digitalRead(BUTTON_PIN) == LOW);
if (down && !wasDown && debounce.accept()) {
  handlePress();
}
wasDown = down;
```

`ChronoDebounce` je **rate-limiter**, nie signálny debouncer: držané tlačidlo vracia `true` každú
periódu locku a zákmit kontaktov môže prejsť. Na skutočné odstránenie zákmitov tlačidiel použi
dedikovanú knižnicu ([Bounce2](https://github.com/thomasfredericks/Bounce2) a podobné) a
`ChronoDebounce` nechaj na IR ovládače, senzory a lacné obmedzenie opakovania.

### Stopky

```cpp
ChronoStopwatch sw;
sw.restart();                  // štart od 0
uint32_t ms = sw.elapsed();    // počíta ďalej
sw.stop();                     // zmrazí; start() pokračuje, reset() vynuluje
```

### Rate limit (klzavé okno)

```cpp
ChronoRate<8> attempts;                     // ring 8 časových slotov

if (attempts.tryAcquire(5, 30000)) {        // prijatý: menej než 5 udalostí za 30 s
  serve();
} else {
  reject();                                 // odmietnuté pokusy sa NEZAZNAMENAJÚ
}

attempts.hit(5, 30000);                     // alternatíva: najprv zaznamenaj, potom
                                            // ohlás, či limit platí
```

`ChronoDebounce` sa pýta *môžem reagovať znova?* (minimálny čas medzi dvoma udalosťami);
`ChronoRate` sa pýta *už bolo príliš veľa udalostí?* (maximálny počet udalostí v klzavom
okne) — klasický vzor too-many-requests / obmedzenie pokusov o prihlásenie.

## API prehľad

### `ChronoTimer`

| Člen | Popis |
|---|---|
| `ChronoTimer()` | Zastavený časovač, perióda 0 ms. |
| `ChronoTimer(periodMs, repeats = 0)` | Nastaví a spustí časovač teraz. `repeats`: 0 = navždy, 1 = jednorazovo, N = N krát (**hodnoty nad 255 sa orezú na 255**). |
| `static ChronoTimer::once(periodMs)` | Bežiaci jednorazový časovač (`repeats` = 1). |
| `static ChronoTimer::repeat(periodMs, n)` | Bežiaci N-násobný časovač. `n = 0` znamená navždy (ako konštruktor); hodnoty nad 255 sa orezú. |
| `begin(periodMs, repeats = 0)` | Premenuje a spustí teraz (resetuje sériu; režim s pevnou frekvenciou ostáva). |
| `start()` / `restart()` | Spustí celú sériu odznova od teraz (perióda aj počet ostávajú). Oba názvy sú to isté volanie: `start()` patrí k `stop()`, `restart()` sa číta lepšie po `due()`. **Nie je to resume** — pauznutý časovač ostane pauznutý, kým nezavoláš `resume()`, a `ChronoStopwatch::start()` je opak (pokračuje od hodnoty, ktorú `stop()` zmrazil). |
| `stop()` | Zastaví; `elapsed()` bude 0, perióda, počet opakovaní aj režim s pevnou frekvenciou ostávajú. |
| `pause()` / `resume()` | Zmrazí progres / pokračuje so zvyšným časom. Počet opakovaní sa nemení. |
| `due()` | `true` raz za periódu a re-armuje sa; jednorazový sa po odpálení zastaví, N-násobný po poslednom odpálení. `false` keď je zastavený alebo pauznutý. |
| `trigger()` | Spraví, že najbližšie `due()` vráti `true` hneď; perióda sa nemení. Zastavený časovač spustí, pauznutý nechá pauznutý, v konečnej sérii sa počíta ako jedno odpálenie. Armed stav prežije `setPeriod()` aj `pause()`/`resume()`. |
| `expired()` | Nekonzumujúci test: `true`, keď perióda uplynula (alebo je časovač armed cez `trigger()`). |
| `setFixedRate(on = true)` / `isFixedRate()` | Režim bez driftu: ostane na pôvodnej mriežke namiesto re-armu od okamihu odpálenia (viď Poznámky). Default vypnutý. |
| `elapsed()` / `remaining()` | Progres v ms / zostávajúci čas v ms (zmrazené počas pauzy). V armed stave cez `trigger()` hlási periódu ako uplynutú. |
| `period()` / `setPeriod(ms)` | Prečíta / zmení periódu; fáza sa zachová. |
| `repeatsLeft()` | Odpálenia, ktoré ešte prídu (0 = navždy, alebo už nič po poslednom). |
| `isRunning()` / `isPaused()` / `isOneShot()` / `isStopped()` | Dotazy na stav. Pauznutý časovač **nie je** running; `isStopped()` je true len keď nie je ani running ani pauznutý. `isOneShot()` znamená `repeats == 1`. |

### `ChronoDebounce`

| Člen | Popis |
|---|---|
| `ChronoDebounce()` | Žiadny lock (0 ms): `accept()` je `true` pri každom volaní, kým sa nepoužije `setLock()`. |
| `ChronoDebounce(lockMs)` | Dĺžka locku medzi dvoma akceptovanými udalosťami. |
| `accept()` | `true` prvý raz a potom raz za lock; reštartuje lock. |
| `ready()` | Nekonzumujúci test (`true`, keď lock nie je aktívny). |
| `reset()` | Zruší lock (najbližšie `accept()` je `true`). |
| `setLock(ms)` / `lock()` | Zmení / prečíta dĺžku locku. |

### `ChronoStopwatch`

| Člen | Popis |
|---|---|
| `start()` / `stop()` | Štart/pokračovanie, zastavenie (hodnota sa drží). Idempotentné. |
| `reset()` / `restart()` | Vynuluje a zastaví / vynuluje a spustí. |
| `elapsed()` | Dosiaľ nazbierané milisekundy. |
| `isRunning()` | Dotaz na stav. |

### `ChronoRate<N>`

Šablóna nad počtom časových slotov (footprint `4*N + 4` bajtov; pravidlo je
`N >= maxCount` - väčší `maxCount` sa oreže na `N`).

| Člen | Popis |
|---|---|
| `ChronoRate<N>()` | Prázdny limiter: každý slot vynulovaný, pripravený na použitie (bezpečné na globálnej úrovni). |
| `note()` | Zaznamená udalosť aktuálnym časom a posunie ring. |
| `count(windowMs)` | Udalosti za posledných `windowMs` ms, saturované na `N`. Nekonzumujúce. |
| `tryAcquire(maxCount, windowMs)` | **Brána.** Zapíše udalosť a vráti `true` len keď je v okne menej než `maxCount` udalostí; na limite vráti `false` *bez* záznamu (odmietnuté pokusy okno nepredĺžia). `maxCount` sa oreže na `N`. |
| `hit(maxCount, windowMs)` | Zaznamenaj a ohlás: zapíše udalosť a vráti `true`, keď okno drží aspoň `maxCount` udalostí (orezané na `N`). Nie je brána - použi `tryAcquire()`. |
| `clear()` | Zabudne všetky zaznamenané udalosti. |

## Poznámky a limity

* **Pretečenie (wraparound)** — porovnanie je `(uint32_t)(now - start) >= period`, takže funguje
  aj cez pretočenie `millis()`. Periódy drž pod 2^31 ms (~24,8 dňa), aby bol výsledok jednoznačný.
* **Tri stavy** — running (počíta), paused (progres zmrazený) a stopped (nečinný). Pauznutý
  časovač hlási `isRunning() == false`; na rozlíšenie použi `isPaused()`, alebo `isStopped()`
  pre „ani jedno“.
* **Zastavený = zahodený progres** — `stop()` (a posledné odpálenie jednorazového/N-násobného
  časovača) nechá `elapsed() == 0` a `remaining() == period()`. Ak chceš progres držať, použi
  `pause()`.
* **Počet opakovaní** — 0 = navždy (default), 1 = jednorazovo, N = N krát (jeden bajt stavu:
  **hodnoty nad 255 sa orezú na 255**, nikdy sa nepretočia). Počet sa obnoví pri `begin()`,
  `start()` a `restart()`, nie pri `resume()`. `repeat(ms, 0)` znamená navždy, rovnako ako
  konštruktor.
* **`start()` nie je `resume()`** — `start()` / `restart()` začnú sériu odznova od 0 (aj pauznutý
  časovač sa reštartuje); `resume()` pokračuje s časom, ktorý pauznutému ostal.
  `ChronoStopwatch::start()` je opak `ChronoTimer::start()`: pokračuje od hodnoty, ktorú `stop()`
  zmrazil.
* **`trigger()` odpáli, nepresúva fázu** — armed stav je príznak: prežije `setPeriod()` aj
  `pause()`/`resume()`, zatiaľ čo `stop()`, `begin()` a `start()` ho zrušia. V armed stave
  `elapsed()` hlási periódu (`remaining()` je `0`, `expired()` je `true` — pauznutý časovač však
  hlási `expired() == false` a je due hneď po `resume()`); spúšťaná udalosť sa počíta ako ďalšie
  odpálenie a nasledujúca perióda začína od tohto okamihu.
* **Bez dobiehania** — ak polluješ menej často než je perióda, `due()` odpáli raz a re-armuje sa
  od *teraz*. Ak potrebuješ vedieť, ako veľmi si bol pozadu, prečítaj `elapsed()`.
* **Režim s pevnou frekvenciou (bez driftu)** — pri 7 ms pollovaní 1 s časovač odpáli ~3596× za
  hodinu v default režime (každé odpálenie sa re-armuje od oneskoreného pollu).
  `setFixedRate(true)` udrží časovač na pôvodnej mriežke (`start_ += period * (elapsed / period)`):
  presne 3600 odpálení za hodinu, fáza sa drží a zmeškané periódy sa stále nedobiehajú dávkou. Je
  to režim, nie stav (prežije `begin()`/`start()`/`stop()`), ignoruje sa pri perióde 0 ms a
  triggerované odpálenie mriežku pre-ukotví na ten okamih.
* **Perióda 0 ms** znamená, že `due()` vráti `true` pri každom volaní.
* **Pravidlo pre `ChronoRate<N>`: `N >= maxCount`** — `count()` nikdy nepresiahne počet
  slotov v ringu, takže `N == maxCount` funguje, zatiaľ čo `maxCount > N` by sa nikdy nedal
  dosiahnuť; `tryAcquire()` aj `hit()` orežú `maxCount` na `N`, takže efektívny limit je
  `min(maxCount, N)`. Požiadavky bráň cez `tryAcquire()`: najprv kontroluje a zaznamenáva
  len prijaté udalosti (odmietnuté pokusy okno neudržia plné), kým `hit()` zapíše každú
  udalosť a až potom ohlási stav. Okno je argument každého volania (ring si pamätá len časové
  pečiatky); udalosti zaznamenané o `millis() == 0` sa počítajú ako každá iná. Rovnako ako
  každá história založená na `millis()`, slot, ktorý sa neprepísal celý wrap 2^32 ms, sa
  opäť tvári ako čerstvý - ak na tom záleží, zavolaj `clear()` po veľmi dlhom nečinnom
  období.
* **ISR** — triedy len čítajú `millis()`; nečakaj, že `millis()` pôjde v ISR dopredu (prerušenie
  časovača nemôže bežať, kým je tvoj ISR aktívny).
* **Multicore** (ESP32 / RP2040 / RP2350) — nie je thread-safe; používaj jednu inštanciu z jedného
  kontextu (jeden `loop()` alebo jedna úloha).
* **Vlastné hodiny** — definuj `CHRONO_TIMER_USER_CLOCK` a poskytni `uint32_t chronoTimerMillis();`
  pre inú časovú základňu (falošné hodiny v testoch, RTC, `micros() / 1000`, ...). Pozor: je to
  globálny prepínač pre celý preklad, miešať ms a µs časovače v jednom projekte sa nedá.

## Príklady

| Skica | Ukazuje |
|---|---|
| `BlinkWithoutDelay` | klasické blikanie s periodickým časovačom |
| `PeriodicTasks` | niekoľko nezávislých úloh v jednom `loop()` |
| `OneShot` | jednorazový časovač s pauzou a `elapsed()`/`remaining()` |
| `RepeatNTimes` | `repeat()` + `trigger()`: blikni 5× po stlačení tlačidla |
| `Debounce` | detekcia hrany + rate-limiting tlačidla cez `ChronoDebounce` |
| `RateLimit` | klzavé okno: 5 pokusov tlačidlom za 30 s (`ChronoRate<N>`) |

## Migrácia z ručných časovačov

```cpp
// predtým
static uint32_t last = 0;
if (millis() - last >= 500) {
  last = millis();
  doTheWork();
}

// potom
ChronoTimer poll(500);
...
if (poll.due()) {
  doTheWork();
}
```

`millis() - last >= period` je presne to, čo robí `due()` — rollover-safe a bez pomocnej premennej
`last`. Ak si používal `elapsedMillis` na meranie trvania, použi `ChronoStopwatch`; ak si
porovnával `lastPress` na rate-limit tlačidla alebo IR ovládača, použi `ChronoDebounce`.

## Testy

Unit testy bežia na hostiteľskom počítači s falošnými hodinami (PlatformIO + Unity, 89 prípadov,
build s `-Wall -Wextra -Werror`):

```sh
pio test -e native
```

a príklady sa kompilujú pre reálne ciele, napr.:

```sh
pio ci --lib="." --board=uno examples/BlinkWithoutDelay
pio ci --lib="." --board=esp32dev examples/PeriodicTasks
pio ci --lib="." --board=pico examples/RepeatNTimes
pio ci --lib="." --board=uno_r4_minima examples/OneShot
```

CI builduje testy plus všetky príklady pre AVR (`uno`), ESP32 (`esp32dev`), ESP8266 (`nodemcuv2`),
RP2040 (`pico`) a Renesas (`uno_r4_minima`) a púšťa `arduino-lint`.

## Prenosnosť

Knižnica potrebuje len `millis()` (32-bitové) a `<stdint.h>`. V CI sa kompiluje pre AVR (Uno),
ESP8266 (NodeMCU v2), ESP32 (esp32dev), RP2040 (`pico`) a Renesas RA4M1 (Uno R4 Minima). RP2350
(Pico 2) bol skompilovaný skôr so staršou platformou `raspberrypi` (board ID `rpipico2`, ktoré už
v PlatformIO board indexe nie je) — nie je v CI. Hlavička je čisté C++98 bez kódu špecifického pre
jadro, takže by mala fungovať na každom inom Arduino-kompatibilnom jadre.

## Licencia

MIT — pozri [LICENSE](LICENSE).
