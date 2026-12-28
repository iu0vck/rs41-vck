(function () {
  'use strict';

  var APP_VERSION = 'v.1def 28/12/26';

  var $ = function (sel, root) { return (root || document).querySelector(sel); };

  var versionEl = document.getElementById('brand-version');
  if (versionEl) versionEl.textContent = APP_VERSION;
  var $$ = function (sel, root) { return Array.prototype.slice.call((root || document).querySelectorAll(sel)); };

  var state = {
    config: {},
    board: 'RSM4x4',
    jobId: null,
    binUrl: null,
    binName: null,
    polling: null,
    building: false,
    uploading: false,
    auth: sessionStorage.getItem('nfwAuth') || null,
    authExp: Number(sessionStorage.getItem('nfwAuthExp')) || 0,
    challengeToken: null,
    symbol: 'O',
    ticker: null,
    tBuild: 0,
    tFlash: 0,
    flashing: false,
    lang: localStorage.getItem('vckLang') === 'it' ? 'it' : 'en'
  };

  var it = {
    "nav.basic": "Impostazioni base",
    "nav.pa": "Abilita PA",
    "nav.tx": "Tempi TX",
    "nav.aprs": "Configurazione APRS",
    "nav.freq": "Frequenza",
    "nav.call": "Nominativo",
    "nav.aprsopts": "Opzioni pacchetto APRS",
    "nav.rtty": "Configurazione RTTY",
    "nav.rttyopts": "Opzioni RTTY",
    "nav.cw": "Configurazione CW",
    "nav.cwopts": "Opzioni CW",
    "nav.other": "Altre impostazioni",
    "nav.xdata": "Modalit\u00e0 porta XDATA",
    "nav.sensors": "Scegli i sensori",
    "nav.gnss": "Impostazioni GNSS",
    "nav.battery": "Gestione batteria",
    "nav.button": "Modalit\u00e0 pulsante",
    "nav.symbol": "Simbolo APRS",
    "nav.offset": "Offset temperatura",
    "nav.cal": "Calibrazione sensore",
    "nav.led": "Modalit\u00e0 LED",
    "nav.flashing": "Programmazione",
    "basic.title": "Impostazioni base",
    "pa.title": "Abilita PA",
    "pa.warn1": "Attenzione! Lascia disabilitato solo per",
    "pa.warn2": "test al banco. La potenza massima senza PA",
    "pa.warn3": "sar\u00e0 quasi zero.",
    "tx.title": "Tempi TX",
    "tx.aprs": "APRS TX ogni",
    "tx.rtty": "RTTY TX ogni",
    "tx.cw": "CW TX ogni",
    "tx.warn1": "Usa tempi ragionevoli!",
    "tx.warn2": "Di solito i beacon trasmettono ogni 10 minuti.",
    "tx.warn3": "Se non lo usi, scrivi 0.",
    "common.enable": "Abilita",
    "common.enabled": "Abilitato",
    "common.disabled": "Disabilitato",
    "common.debug": "Debug",
    "common.frequency": "Frequenza",
    "common.callsign": "Nominativo",
    "common.minutes": "(minuti)",
    "aprs.title": "Configurazione APRS",
    "aprs.enable": "Abilita APRS",
    "aprs.params": "Parametri APRS",
    "aprs.ssid": "SSID APRS",
    "aprs.digi": "Digi APRS",
    "aprs.digissid": "SSID digi APRS",
    "aprs.tail": "Commento APRS",
    "aprs.power": "Potenza APRS",
    "aprs.freqwarn": "Usa 432.500MHz per l\u2019Europa (ITU 1)",
    "aprs.help": "Leggi l\u2019articolo per i valori da inserire!",
    "rtty.title": "Configurazione RTTY",
    "rtty.enable": "Abilita RTTY",
    "rtty.params": "Parametri RTTY",
    "rtty.baud": "Baud RTTY",
    "rtty.bits": "Bit RTTY",
    "rtty.stop": "Bit di stop RTTY",
    "rtty.power": "Potenza RTTY",
    "rtty.freqwarn": "Usa 432.600MHz per l\u2019Europa (ITU 1)",
    "rtty.help": "Leggi l\u2019articolo per i valori da inserire!",
    "cw.title": "Configurazione CW",
    "cw.enable": "Abilita CW",
    "cw.params": "Parametri CW",
    "cw.wpm": "CW WPM",
    "cw.power": "Potenza CW",
    "cw.text": "Testo beacon CW",
    "cw.freqwarn": "Consulta il tuo band plan!",
    "cal.title": "Calibrazione sensore",
    "cal.serial": "Seriale sonda",
    "cal.fetch": "Scarica",
    "cal.clear": "Rimuovi",
    "cal.help": "Opzionale, scarica la configurazione originale Vaisala tramite SondeHub.",
    "offset.title": "Offset temperatura",
    "offset.help": "Valore da sommare/sottrarre alla lettura del sensore di temperatura interno.",
    "led.title": "Modalit\u00e0 LED",
    "led.minimal": "Minimo",
    "led.normal": "Normale",
    "led.full": "Completo",
    "led.h0": "Solo led di stato principali: accensione, GPS e TX. Massima autonomia",
    "led.h1": "Comportamento standard dei LED: ricerca GPS, lock GPS, TX e spegnimento.",
    "led.h2": "Lampeggio verde ogni 10 secondi in aggiunta alle funzioni precedenti. Impatta di pi\u00f9 sull'autonomia",
    "cw.dash": "Ogni \u201c-\u201d = 3 s di portante (\u201c--\u201d = 6 s)",
    "other.title": "Altre impostazioni",
    "other.optional": "*opzionale*",
    "other.xdata": "Modalit\u00e0 porta XDATA",
    "other.xdata.h1": "Nessun output seriale",
    "other.xdata.h2": "dalla porta di",
    "other.xdata.h2b": "programmazione.",
    "other.xdata.h3": "Output seriale,",
    "other.xdata.h4": "[info]/[warn]/[err]",
    "other.xdata.h5": "righe.",
    "other.xdata.h6": "Utile per il debug!",
    "other.sensors": "Scegli i sensori",
    "other.boom": "Boom",
    "other.internal": "Interno",
    "other.sensors.h1": "Leggi i dati dal",
    "other.sensors.h2": "boom sensori originale.",
    "other.sensors.h3": "(consigliato per uso",
    "other.sensors.h4": "come stazione meteo)",
    "other.sensors.h5": "Leggi la temperatura",
    "other.sensors.h6": "dal sensore interno",
    "other.sensors.h7": "dell\u2019MCU.",
    "other.sensors.h8": "(Consigliato per",
    "other.sensors.h9": "modalit\u00e0 solo beacon)",
    "other.gnss": "Impostazioni GNSS",
    "other.gnss.desc": "Ottieni le tue coordinate tramite il GPS integrato. Utile per tracciare i beacon.",
    "other.gnss.more": "Leggi di pi\u00f9 nell\u2019articolo",
    "other.gnss.manual": "Imposta le coordinate manualmente",
    "other.gnss.alt": "ALT (m)",
    "other.battery": "Gestione batteria",
    "other.cutoff": "Tensione di cut-off batteria",
    "other.battery.h1": "Sotto la cutoff la sonda va in sleep, calibra le tue letture con un multimetro",
    "other.voffset": "Correzione lettura",
    "other.button": "Modalit\u00e0 pulsante",
    "other.button.h1": "Tieni premuto 3 s",
    "other.button.h2": "per spegnere.",
    "other.button.h3": "Pulsante ignorato.",
    "other.symbol": "Simbolo APRS",
    "flash.title": "Programmazione",
    "flash.top1": "La configurazione \u00e8 completata. Ora ti servono solo un saldatore, un ST-Link e 3 fili corti. Seguendo lo schema, devi saldare GND, SWCLK e SWDIO. Se non vuoi saldare, puoi usare dei fili in stile DuPont e collegarli al connettore qui sotto.",
    "flash.bot1": "La parte \u201cdifficile\u201d \u00e8 fatta! Per finire, controlla la versione del PCB della tua sonda. La trovi sul lato posteriore (dove \u00e8 saldato il connettore dell\u2019antenna), sotto i codici Data Matrix (QR). Confrontala con le versioni qui sotto. Se \u00e8 una versione diversa, contattami.",
    "flash.newer": "\u263c Pi\u00f9 recenti",
    "flash.older": "\u263c Pi\u00f9 vecchie",
    "flash.button": "Scrivi!",
    "modal.title": "Compila e programma",
    "modal.target": "Scheda di destinazione",
    "modal.verifytext": "Risolvi questa somma per sbloccare la compilazione.",
    "modal.verify": "Verifica",
    "modal.verified": "Verificato.",
    "modal.ready": "Pronto.",
    "modal.step.build": "Compila",
    "modal.step.flash": "Programma",
    "modal.build": "Compila",
    "modal.download": "Scarica .bin",
    "modal.upload": "Carica .bin",
    "modal.flash": "Programma",
    "modal.note": "Per programmare serve Chrome, Edge o Opera da desktop."
  };

  var en = {};


  var itMsg = {
    'Could not load firmware configuration.': 'Impossibile caricare la configurazione del firmware.',
    'Invalid sonde serial (example: W4051156).': 'Seriale sonda non valido (esempio: W4051156).',
    'Download the sonde calibration first, or clear the serial field.': 'Scarica prima la calibrazione della sonda, oppure svuota il campo seriale.',
    'RSM4x2 with the sensor boom needs the factory calibration: enter the serial and download it.': 'La RSM4x2 con sensore boom richiede la calibrazione di fabbrica: inserisci il seriale e scaricala.',
    'Could not load sum.': 'Impossibile caricare la somma.',
    'Type the answer to the sum above.': 'Scrivi il risultato della somma qui sopra.',
    'Verified. Build unlocked.': 'Verificato. Compilazione sbloccata.',
    'Incorrect answer.': 'Risultato errato.',
    'Incorrect answer. Try again.': 'Risultato errato. Riprova.',
    'Verification failed. Try again.': 'Verifica non riuscita. Riprova.',
    'Human verification required': 'Verifica umana richiesta',
    'Verification required: solve the sum, then press Build again.': 'Verifica richiesta: risolvi la somma, poi premi di nuovo Compila.',
    'Verification required: solve the sum, then upload again.': 'Verifica richiesta: risolvi la somma, poi carica di nuovo il file.',
    'Choose a .bin file.': 'Scegli un file .bin.',
    'The .bin file is empty.': 'Il file .bin \u00e8 vuoto.',
    'Must be a .bin file': 'Deve essere un file .bin.',
    'No file': 'Nessun file.',
    'BIN imported successfully': 'BIN importato correttamente.',
    'Upload failed.': 'Caricamento non riuscito.',
    'Uploading': 'Caricamento',
    'Uploaded': 'Caricato',
    'Starting...': 'Avvio...',
    'Queued': 'In coda',
    'Queued.': 'In coda.',
    'next': 'prossimo',
    'Build could not be queued.': 'Impossibile mettere in coda la compilazione.',
    'Build failed.': 'Compilazione non riuscita.',
    'Compile failed.': 'Compilazione non riuscita.',
    'Build job not found.': 'Compilazione non trovata.',
    'Compiling...': 'Compilazione in corso...',
    'Compiling': 'Compilazione',
    'Build complete.': 'Compilazione completata.',
    'Reconnecting...': 'Riconnessione...',
    'Done': 'Completato',
    'Failed': 'Fallito',
    'Erasing': 'Cancellazione',
    'Writing': 'Scrittura',
    'Verifying': 'Verifica',
    'Connecting': 'Connessione',
    'Unlocking': 'Sblocco',
    'Resetting': 'Reset',
    'USB flasher is still loading, try again in a second.': 'Il programmatore USB si sta ancora caricando, riprova tra un secondo.',
    'Downloading firmware...': 'Download del firmware...',
    'Select your ST-Link...': 'Seleziona il tuo ST-Link...',
    'Connecting...': 'Connessione...',
    'Detecting sonde...': 'Rilevamento della sonda...',
    'Sonde locked. Unlocking...': 'Sonda bloccata. Sblocco in corso...',
    'Resetting sonde...': 'Reset della sonda...',
    'Done. Flashed and verified.': 'Fatto. Sonda programmata e verificata.',
    'Unlocked. Reconnecting...': 'Sbloccata. Riconnessione...',
    'The compiled firmware is empty.': 'Il firmware compilato è vuoto.',
    'WebUSB is not available in this browser. Use desktop Chrome, Edge or Opera.': 'WebUSB non è disponibile in questo browser. Usa Chrome, Edge o Opera da desktop.',
    'This MCU is at RDP level 2, which is permanent. It cannot be unlocked by any tool.': 'Questo MCU è al livello RDP 2, che è permanente. Non può essere sbloccato con nessuno strumento.',
    'APRS callsign must be 1-12 letters or digits.': 'Il nominativo APRS deve avere da 1 a 12 lettere o cifre.',
    'RTTY/CW callsign must be 1-12 letters or digits.': 'Il nominativo RTTY/CW deve avere da 1 a 12 lettere o cifre.',
    'APRS frequency must be between 400 and 470 MHz.': 'La frequenza APRS deve essere tra 400 e 470 MHz.',
    'RTTY frequency must be between 400 and 470 MHz.': 'La frequenza RTTY deve essere tra 400 e 470 MHz.',
    'CW frequency must be between 400 and 470 MHz.': 'La frequenza CW deve essere tra 400 e 470 MHz.',
    'APRS SSID must be 0-15.': 'L’SSID APRS deve essere tra 0 e 15.',
    'APRS Digi must look like WIDE1-2, or DIRECT.': 'Il Digi APRS deve essere tipo WIDE1-2, oppure DIRECT.',
    'Voltage correction must be between -1 and 1 V.': 'La correzione di tensione deve essere tra -1 e 1 V.',
    'Tracker mode needs an APRS interval of at least 1 minute.': 'In modalità tracker serve un intervallo APRS di almeno 1 minuto.',
    'Radio power must be 0-7.': 'La potenza radio deve essere tra 0 e 7.',
    'RTTY baud must be 10-300.': 'Il baud RTTY deve essere tra 10 e 300.',
    'RTTY bits must be 5-8.': 'I bit RTTY devono essere tra 5 e 8.',
    'RTTY stop bits must be 1, 1.5 or 2.': 'I bit di stop RTTY devono essere 1, 1,5 o 2.',
    'CW speed must be 1-99 WPM.': 'La velocità CW deve essere tra 1 e 99 WPM.',
    'TX intervals must be between 0 and 99 minutes.': 'Gli intervalli TX devono essere tra 0 e 99 minuti.',
    'Latitude must be between -90 and 90.': 'La latitudine deve essere tra -90 e 90.',
    'Longitude must be between -180 and 180.': 'La longitudine deve essere tra -180 e 180.',
    'Battery cutoff must be between 0 and 9.99 V.': 'Il cut-off batteria deve essere tra 0 e 9,99 V.'
  };

  var itPatterns = [
    [/^(\d+) ahead$/, '$1 davanti'],
    [/^Uploading (.+)\.\.\.$/, 'Caricamento di $1...'],
    [/^BIN loaded: (.*)\. Ready to flash\.$/, 'BIN caricato: $1. Pronto per la programmazione.'],
    [/^BIN loaded: (.*)$/, 'BIN caricato: $1'],
    [/^Uploaded firmware: (.*)$/, 'Firmware caricato: $1'],
    [/^Could not import BIN: (.*)$/, 'Impossibile importare il BIN: $1'],
    [/^Build finished: (.*)$/, 'Compilazione terminata: $1'],
    [/^Flashing (\d+) bytes\.\.\.$/, 'Scrittura di $1 byte...'],
    [/^Could not fetch the compiled firmware \((.*)\)\.$/, 'Impossibile scaricare il firmware compilato ($1).'],
    [/^Browser flashing is not available for board "(.*)"\. [\s\S]*$/, 'La programmazione dal browser non è disponibile per la scheda "$1". Usa OpenOCD o STM32CubeProgrammer: consulta la guida alla programmazione.'],
    [/^Could not identify the MCU over SWD[\s\S]*?(\([^()]*\/ then [^()]*\))$/, 'Impossibile identificare l’MCU via SWD, né con la sonda in funzione né tenuta in reset. Controlla i collegamenti dell’ST-Link (SWDIO, SWCLK, GND e NRST se il tuo adattatore lo ha) e che la sonda sia alimentata. $1'],
    [/^No ST-Link selected\.[\s\S]*$/, 'Nessun ST-Link selezionato. Se era già collegato, riprova e selezionalo. Se l’elenco era vuoto, il sistema operativo non concede ancora l’accesso al browser: apri “Prima configurazione” qui sotto (Zadig/WinUSB su Windows, una regola udev su Linux), poi ricollega l’ST-Link. In alternativa puoi programmare con uno strumento desktop (vedi la guida alla programmazione, metodo D).'],
    [/^The connected MCU \((.*?)\) does not match the selected board (\S+)\. [\s\S]*$/, 'L’MCU collegato ($1) non corrisponde alla scheda selezionata ($2). Scegli la scheda che corrisponde alla tua sonda.'],
    [/^The sonde is still protected after the unlock attempt \(([\s\S]*?)\)\. [\s\S]*$/, 'La sonda è ancora protetta dopo il tentativo di sblocco ($1). Spegni e riaccendi la sonda e riprova, oppure rimuovi la protezione con STM32CubeProgrammer: consulta la guida alla programmazione.'],
    [/^The sonde reports no readable flash size[\s\S]*$/, 'La sonda non riporta una dimensione flash leggibile, ma i suoi registri di protezione risultano sbloccati. Mi rifiuto di programmare un componente di dimensione sconosciuta. Spegni e riaccendi la sonda e riprova, oppure usa STM32CubeProgrammer: consulta la guida alla programmazione.'],
    [/^The sonde was unlocked and erased[\s\S]*$/, 'La sonda è stata sbloccata e cancellata, ma non è stato possibile ricollegarla automaticamente per programmarla. Spegni e riaccendi la sonda (e ricollega l’ST-Link se serve), poi premi di nuovo Programma: ora l’MCU è aperto.']
  ];

  function tr(text) {
    if (state.lang !== 'it' || text == null) return text;
    var str = String(text);
    if (Object.prototype.hasOwnProperty.call(itMsg, str)) return itMsg[str];
    for (var i = 0; i < itPatterns.length; i++) {
      if (itPatterns[i][0].test(str)) return str.replace(itPatterns[i][0], itPatterns[i][1]);
    }
    return str;
  }

  function captureEnglish() {
    $$('[data-i18n]').forEach(function (el) {
      var key = el.getAttribute('data-i18n');
      if (!(key in en)) en[key] = el.textContent;
    });
  }

  function applyLanguage(lang) {
    state.lang = lang;
    localStorage.setItem('vckLang', lang);
    $$('.lang').forEach(function (b) { b.classList.toggle('active', b.getAttribute('data-lang') === lang); });
    $$('[data-i18n]').forEach(function (el) {
      var key = el.getAttribute('data-i18n');
      var text = lang === 'it' && it[key] != null ? it[key] : en[key];
      if (text != null) el.textContent = text;
    });
    document.documentElement.lang = lang;
    refreshSymbolLabels();
    renderCalStatus();
    fitTexts();
  }

  function toast(msg, kind) {
    var wrap = $('#toasts');
    var el = document.createElement('div');
    el.className = 'toast' + (kind ? ' ' + kind : '');
    el.textContent = tr(msg);
    wrap.appendChild(el);
    setTimeout(function () {
      el.style.opacity = '0';
      setTimeout(function () { el.remove(); }, 300);
    }, 4200);
  }

  function num(id) {
    var v = parseFloat($(id).value.replace(',', '.'));
    return isFinite(v) ? v : 0;
  }

  function parseBattOffset() {
    var v = parseFloat(String($('#f-batt-offset').value).replace(',', '.'));
    return Math.round(clampNum(isFinite(v) ? v : 0, -1, 1) * 100) / 100;
  }

  function fmtBattOffset(v) {
    v = Math.round(clampNum(v, -1, 1) * 100) / 100;
    return (v > 0 ? '+' : '') + v.toFixed(2);
  }

  function wireDecimal(sel, opts, fmt) {
    var el = $(sel);
    if (!el) return;
    el.addEventListener('input', function () {
      var raw = el.value;
      var caret = el.selectionStart == null ? raw.length : el.selectionStart;
      var out = '', newCaret = 0, sep = false, ints = 0, decs = 0;
      for (var i = 0; i <= raw.length; i++) {
        if (i === caret) newCaret = out.length;
        if (i === raw.length) break;
        var ch = raw.charAt(i);
        if (opts.neg && ch === '-' && out === '') out = '-';
        else if (ch >= '0' && ch <= '9') {
          if (sep) { if (decs < opts.dec) { out += ch; decs++; } }
          else if (ints < opts.ints) { out += ch; ints++; }
        } else if ((ch === '.' || ch === ',') && !sep) {
          if (ints === 0) { out += '0'; ints = 1; }
          out += '.';
          sep = true;
        }
      }
      if (out !== raw) {
        el.value = out;
        try { el.setSelectionRange(newCaret, newCaret); } catch (e) {  }
      }
    });
    el.addEventListener('blur', function () {
      var v = parseFloat(el.value.replace(',', '.'));
      if (!isFinite(v)) v = 0;
      el.value = fmt(v);
    });
    el.addEventListener('focus', function () { setTimeout(function () { el.select(); }, 0); });
    if (opts.step) {
      el.addEventListener('keydown', function (ev) {
        var cur = parseFloat(el.value.replace(',', '.'));
        if (!isFinite(cur)) cur = 0;
        if (ev.key === 'ArrowUp') { ev.preventDefault(); el.value = fmt(cur + opts.step); }
        if (ev.key === 'ArrowDown') { ev.preventDefault(); el.value = fmt(cur - opts.step); }
      });
    }
  }

  function wireBatteryFields() {
    wireDecimal('#f-batt-cutoff', { ints: 1, dec: 2 }, fmtVolts);
    wireDecimal('#f-batt-offset', { ints: 1, dec: 2, neg: true, step: 0.05 }, fmtBattOffset);
    var minus = $('#btn-batt-minus'), plus = $('#btn-batt-plus');
    if (minus) minus.addEventListener('click', function () { $('#f-batt-offset').value = fmtBattOffset(parseBattOffset() - 0.05); });
    if (plus) plus.addEventListener('click', function () { $('#f-batt-offset').value = fmtBattOffset(parseBattOffset() + 0.05); });
  }

  function intval(id) { return Math.round(num(id)); }

  function updateTailCount() {
    var el = $('#f-aprs-tail'), out = $('#tail-count');
    if (!el || !out) return;
    var max = Number(el.getAttribute('maxlength')) || 64;
    var n = String(el.value).replace(/^\s+/, '').length;
    out.textContent = n + '/' + max;
    out.classList.toggle('full', n >= max);
  }

  function setVal(id, v) {
    if (v == null || v === '') return;
    $(id).value = String(v);
  }

  function fmtMinutes(seconds) {
    var m = Number(seconds) / 60;
    if (!isFinite(m)) return '0';
    return String(clampInt(m, 0, 99));
  }

  function clampInt(v, min, max) {
    v = Math.round(Number(v));
    if (!isFinite(v)) v = min;
    return Math.min(max, Math.max(min, v));
  }

  function clampNum(v, min, max) {
    v = Number(v);
    if (!isFinite(v)) v = min;
    return Math.min(max, Math.max(min, v));
  }

  function fmtFreq(v) {
    return clampNum(v, 400, 470).toFixed(3);
  }

  function fmtVolts(v) {
    return clampNum(v, 0, 9.99).toFixed(2);
  }

  function selectSeg(selector, value, attr) {
    $$(selector).forEach(function (b) {
      b.classList.toggle('active', String(b.getAttribute(attr)).toLowerCase() === String(value).toLowerCase());
    });
  }

  function syncSensorPanels() {
    var other = $('#other');
    if (!other) return;
    var sensor = selectValue('.sensor-mode', 'data-mode') === 'boom' ? 'boom' : 'internal';
    other.setAttribute('data-sensor', sensor);
    var navSensor = $('#nav-sensor-link');
    if (navSensor) navSensor.setAttribute('data-sensor', sensor);
    fitTexts();
  }

  function syncGnssPanels() {
    var box = $('#other .o-gnss');
    if (!box) return;
    box.setAttribute('data-gnss', selectValue('.gnss-mode', 'data-mode') !== '0' ? 'on' : 'off');
    fitTexts();
  }

  function syncLedHelp() {
    var mode = selectValue('.led-mode', 'data-mode') || '1';
    $$('#led-help p').forEach(function (p) { p.classList.toggle('on', p.getAttribute('data-led') === mode); });
  }

  function parseOffset() {
    var v = parseFloat(String($('#f-temp-offset').value).replace(',', '.'));
    return Math.round(clampNum(isFinite(v) ? v : 0, -30, 30) * 10) / 10;
  }

  function fmtOffset(v) {
    v = Math.round(clampNum(v, -30, 30) * 10) / 10;
    return (v > 0 ? '+' : '') + v.toFixed(1);
  }

  function wireOffset() {
    var el = $('#f-temp-offset');
    if (!el) return;
    el.addEventListener('input', function () {
      var raw = el.value, out = '', ints = 0, decs = 0, sep = false;
      for (var i = 0; i < raw.length; i++) {
        var ch = raw.charAt(i);
        if ((ch === '-' || ch === '+') && out === '') out = ch;
        else if (ch >= '0' && ch <= '9') {
          if (sep) { if (decs < 1) { out += ch; decs++; } }
          else if (ints < 2) { out += ch; ints++; }
        } else if ((ch === '.' || ch === ',') && !sep) {
          if (ints === 0) { out += '0'; ints = 1; }
          out += '.'; sep = true;
        }
      }
      if (out !== raw) el.value = out;
    });
    el.addEventListener('blur', function () { el.value = fmtOffset(parseOffset()); });
    el.addEventListener('focus', function () { setTimeout(function () { el.select(); }, 0); });
    el.addEventListener('keydown', function (ev) {
      if (ev.key === 'ArrowUp') { ev.preventDefault(); el.value = fmtOffset(parseOffset() + 0.5); }
      if (ev.key === 'ArrowDown') { ev.preventDefault(); el.value = fmtOffset(parseOffset() - 0.5); }
    });
    $('#btn-off-plus').addEventListener('click', function () { el.value = fmtOffset(parseOffset() + 0.5); });
    $('#btn-off-minus').addEventListener('click', function () { el.value = fmtOffset(parseOffset() - 0.5); });
  }

  function selectValue(selector, attr) {
    var b = $(selector + '.active');
    return b ? b.getAttribute(attr) : null;
  }

  function stripUnsafe(s) {
    return String(s == null ? '' : s).replace(/["\\]/g, '').replace(/[\u0000-\u001f]/g, '');
  }

  function stageScale() {
    var s = parseFloat(getComputedStyle(document.documentElement).getPropertyValue('--s'));
    return isFinite(s) && s > 0 ? s : 1;
  }

  function textWidth(el) {
    var range = document.createRange();
    range.selectNodeContents(el);
    return range.getBoundingClientRect().width / stageScale();
  }

  function shrinkTo(el, avail, minRatio) {
    if (!el || !avail || avail < 6) return;
    el.style.fontSize = '';
    var size = parseFloat(getComputedStyle(el).fontSize);
    var min = Math.max(7, size * (minRatio || 0.75));
    var guard = 0;
    while (size > min && textWidth(el) > avail - 0.5 && guard++ < 120) {
      size = Math.max(min, size - 0.5);
      el.style.fontSize = size + 'px';
    }
  }

  function shrinkToHeight(el, maxH, minRatio) {
    if (!el || !maxH || maxH < 20) return;
    el.style.fontSize = '';
    el.style.lineHeight = '';
    var cs = getComputedStyle(el);
    var size = parseFloat(cs.fontSize);
    var lh = parseFloat(cs.lineHeight);
    var ratio = isFinite(lh) && size ? lh / size : 1.3;
    var min = Math.max(8, size * (minRatio || 0.6));
    var guard = 0;
    while (el.offsetHeight > maxH && size > min && guard++ < 120) {
      size = Math.max(min, size - 0.5);
      el.style.fontSize = size + 'px';
      el.style.lineHeight = (size * ratio) + 'px';
    }
  }

  function fitTexts() {
    var resettable = '.plaque h2, .subpanel h3, .o-sub h3, .tx-row .lbl, .row .lbl, ' +
      '.o-batt-row .lbl, .seg, .cal-btn, .flash-button, .board-card .name, .board-card .family, .flash-copy p, ' +
      '.o-help-row p, .o-done, .hint .ln, .nav-sub a, .modal h2';
    $$(resettable).forEach(function (el) { el.style.fontSize = ''; el.style.lineHeight = ''; });

    $$('.plaque h2').forEach(function (el) {
      var box = el.closest('.plaque');
      if (box) shrinkTo(el, box.clientWidth - 104, 0.72);
    });
    $$('.subpanel h3, .o-sub h3').forEach(function (el) {
      shrinkTo(el, el.clientWidth - 14, 0.8);
    });
    $$('.tx-row .lbl, .row .lbl').forEach(function (el) {
      shrinkTo(el, el.clientWidth, 0.72);
    });
    $$('.o-batt-row').forEach(function (row) {
      var lbl = $('.lbl', row);
      if (!lbl) return;
      var s = stageScale();
      var used = 0;
      Array.prototype.forEach.call(row.children, function (child) {
        if (child !== lbl) used += child.getBoundingClientRect().width / s;
      });
      var gaps = Math.max(0, row.children.length - 1) * 10;
      shrinkTo(lbl, row.clientWidth - used - gaps - 16, 0.72);
    });
    $$('.seg, .cal-btn, .flash-button').forEach(function (el) {
      shrinkTo(el, el.clientWidth - 8, 0.72);
    });
    $$('.board-card .name').forEach(function (el) {
      var card = el.closest('.board-card');
      if (card) shrinkTo(el, card.clientWidth - 12, 0.8);
    });
    $$('.board-card .family').forEach(function (el) {
      var card = el.closest('.board-card');
      if (card) shrinkTo(el, card.clientWidth - 10, 0.8);
    });
    $$('.flash-copy p').forEach(function (el) {
      var box = el.closest('.flash-textbox');
      if (box) shrinkToHeight(el, box.clientHeight - 16, 0.6);
    });
    $$('.o-help-row p').forEach(function (el) {
      if (getComputedStyle(el).whiteSpace === 'normal') return;
      shrinkTo(el, el.clientWidth, 0.8);
    });
    $$('.o-done').forEach(function (el) {
      shrinkTo(el, el.clientWidth - 8, 0.8);
    });
    $$('.hint .ln').forEach(function (el) {
      var box = el.closest('.hint');
      if (box) shrinkTo(el, box.clientWidth - 10, 0.8);
    });
    $$('.nav-sub a').forEach(function (el) {
      shrinkTo(el, el.clientWidth - 78, 0.8);
    });
    $$('.modal h2').forEach(function (el) {
      var box = el.closest('.modal');
      if (box) shrinkTo(el, box.clientWidth - 110, 0.8);
    });
  }

  function applyConfig(c) {
    if (!c) return;
    state.config = c;

    var paEl = $('#f-radio-pa');
    if (paEl) paEl.checked = c.radioEnablePA !== false;
    $('#f-aprs-enable').checked = !!c.aprsEnable;
    $('#f-rtty-enable').checked = !!c.rttyEnable;
    $('#f-cw-enable').checked = !!c.morseEnable;

    if (c.aprsSsid != null) setVal('#f-aprs-ssid', c.aprsSsid);
    if (c.aprsDigi != null) setVal('#f-aprs-digi', c.aprsDigi + (Number(c.aprsDigiSsid) > 0 ? '-' + c.aprsDigiSsid : ''));
    selectSeg('.tx-mode', c.trackerMode === true ? 'tracker' : 'beacon', 'data-mode');
    if (c.batteryVoltageOffset != null) setVal('#f-batt-offset', fmtBattOffset(c.batteryVoltageOffset));
    if (c.aprsRadioPower != null) setVal('#f-aprs-power', c.aprsRadioPower);
    if (c.aprsCall != null) setVal('#f-aprs-call', c.aprsCall);
    if (c.aprsFreqTable && c.aprsFreqTable.length) setVal('#f-aprs-freq', fmtFreq(c.aprsFreqTable[0]));
    if (c.aprsComment != null) setVal('#f-aprs-tail', String(c.aprsComment).replace(/^\s+/, ''));
    updateTailCount();
    if (c.aprsTimeSyncSeconds != null) setVal('#f-aprs-min', fmtMinutes(c.aprsTimeSyncSeconds));

    if (c.rttyFrequencyMhz != null) setVal('#f-rtty-freq', fmtFreq(c.rttyFrequencyMhz));
    if (c.rttyBitDelay) setVal('#f-rtty-baud', Math.round(1000000 / c.rttyBitDelay));
    if (c.rttyBits != null) setVal('#f-rtty-bits', c.rttyBits);
    if (c.rttyStopBits != null) setVal('#f-rtty-stop', c.rttyStopBits);
    if (c.rttyRadioPower != null) setVal('#f-rtty-power', c.rttyRadioPower);
    if (c.rttyTimeSyncSeconds != null) setVal('#f-rtty-min', fmtMinutes(c.rttyTimeSyncSeconds));

    if (c.morseFrequencyMhz != null) setVal('#f-cw-freq', fmtFreq(c.morseFrequencyMhz));
    if (c.morseUnitTime) setVal('#f-cw-wpm', clampInt(1200 / c.morseUnitTime, 1, 99));
    if (c.morseRadioPower != null) setVal('#f-cw-power', c.morseRadioPower);
    if (c.morseTimeSyncSeconds != null) setVal('#f-cw-min', fmtMinutes(c.morseTimeSyncSeconds));
    if (c.morseBeaconText != null) setVal('#f-cw-text', c.morseBeaconText);

    var call = c.CALLSIGN || c.aprsCall || 'N0CALL';
    setVal('#f-rtty-call', call);
    setVal('#f-cw-call', call);

    selectSeg('.xdata-mode', c.xdataPortMode === 1 ? '1' : '0', 'data-mode');
    selectSeg('.sensor-mode', c.sensorBoomEnable === true ? 'boom' : 'internal', 'data-mode');
    syncSensorPanels();
    if (c.internalTempOffsetC != null) setVal('#f-temp-offset', fmtOffset(c.internalTempOffsetC));
    selectSeg('.led-mode', String(clampInt(c.ledMode != null ? c.ledMode : 1, 0, 2)), 'data-mode');
    syncLedHelp();
    selectSeg('.gnss-mode', Number(c.gpsOperationMode) === 0 ? '0' : '1', 'data-mode');
    syncGnssPanels();
    selectSeg('.button-mode', Number(c.buttonMode) > 0 ? '1' : '0', 'data-mode');
    if (c.aprsSymbolCode) selectSymbol(String(c.aprsSymbolCode));

    if (c.gpsLat != null) setVal('#f-gps-lat', clampNum(c.gpsLat, -90, 90).toFixed(4));
    if (c.gpsLong != null) setVal('#f-gps-lon', clampNum(c.gpsLong, -180, 180).toFixed(4));
    if (c.gpsAlt != null) setVal('#f-gps-alt', String(Math.round(clampNum(c.gpsAlt, -500, 50000))));
    if (c.batteryCutOffVoltage != null) setVal('#f-batt-cutoff', fmtVolts(c.batteryCutOffVoltage));

    if (c._platform === 'RSM4x2') selectBoard('RSM4x2');
    else if (c._platform === 'RSM4x4') selectBoard('RSM4x4');
  }

  function loadConfig() {
    return fetch('/api/config', { cache: 'no-store' })
      .then(function (r) { return r.json(); })
      .then(function (j) {
        if (j && j.ok && j.config) {
          applyConfig(j.config);
          var v = j.config._nfw_version || '';
          $('#modal-version').textContent = v || 'RS41-VCK';
          fitTexts();
        } else if (j && j.error) {
          toast(j.error, 'err');
        }
      })
      .catch(function () { toast('Could not load firmware configuration.', 'err'); });
  }

  function readConfig() {
    var errors = [];
    function bad(msg) { errors.push(tr(msg)); }

    var callsign = stripUnsafe($('#f-rtty-call').value).trim().toUpperCase();
    var aprsCall = stripUnsafe($('#f-aprs-call').value).trim().toUpperCase();
    if (!/^[A-Z0-9]{1,12}$/.test(aprsCall)) bad('APRS callsign must be 1-12 letters or digits.');
    if (!/^[A-Z0-9]{1,12}$/.test(callsign)) bad('RTTY/CW callsign must be 1-12 letters or digits.');

    var freq = num('#f-aprs-freq');
    var rttyFreq = num('#f-rtty-freq');
    var cwFreq = num('#f-cw-freq');
    if (freq < 400 || freq > 470) bad('APRS frequency must be between 400 and 470 MHz.');
    if (rttyFreq < 400 || rttyFreq > 470) bad('RTTY frequency must be between 400 and 470 MHz.');
    if (cwFreq < 400 || cwFreq > 470) bad('CW frequency must be between 400 and 470 MHz.');

    var ssid = intval('#f-aprs-ssid');
    var path = stripUnsafe($('#f-aprs-digi').value).trim().toUpperCase();
    var pm = /^([A-Z0-9]{1,6})(?:-(\d{1,2}))?$/.exec(path);
    var digiSsid = pm && pm[2] ? Number(pm[2]) : 0;
    if (ssid < 0 || ssid > 15) bad('APRS SSID must be 0-15.');
    if (path && (!pm || digiSsid > 15)) bad('APRS Digi must look like WIDE1-2, or DIRECT.');
    var gnssOn = selectValue('.gnss-mode', 'data-mode') !== '0';
    var tracker = gnssOn && selectValue('.tx-mode', 'data-mode') === 'tracker';
    var vOff = parseFloat(String($('#f-batt-offset').value).replace(',', '.')) || 0;
    if (vOff < -1 || vOff > 1) bad('Voltage correction must be between -1 and 1 V.');
    if (tracker && intval('#f-aprs-min') < 1) bad('Tracker mode needs an APRS interval of at least 1 minute.');

    var ap = intval('#f-aprs-power'), rp = intval('#f-rtty-power'), cp = intval('#f-cw-power');
    [ap, rp, cp].forEach(function (p) {
      if (p < 0 || p > 7) bad('Radio power must be 0-7.');
    });

    var baud = intval('#f-rtty-baud');
    if (baud < 10 || baud > 300) bad('RTTY baud must be 10-300.');
    var bits = intval('#f-rtty-bits');
    if (bits < 5 || bits > 8) bad('RTTY bits must be 5-8.');
    var stop = num('#f-rtty-stop');
    if ([1, 1.5, 2].indexOf(stop) === -1) bad('RTTY stop bits must be 1, 1.5 or 2.');

    var wpm = intval('#f-cw-wpm');
    if (wpm < 1 || wpm > 99) bad('CW speed must be 1-99 WPM.');

    var tx = ['#f-aprs-min', '#f-rtty-min', '#f-cw-min'].map(function (sel) {
      return intval(sel);
    });
    tx.forEach(function (m) {
      if (m < 0 || m > 99) bad('TX intervals must be between 0 and 99 minutes.');
    });

    var lat = num('#f-gps-lat'), lon = num('#f-gps-lon');
    if (lat < -90 || lat > 90) bad('Latitude must be between -90 and 90.');
    if (lon < -180 || lon > 180) bad('Longitude must be between -180 and 180.');
    var alt = Math.round(num('#f-gps-alt'));
    if (alt < -500 || alt > 50000) bad('Altitude must be between -500 and 50000 m.');
    var cutoff = num('#f-batt-cutoff');
    if (cutoff < 0 || cutoff > 9.99) bad('Battery cutoff must be between 0 and 9.99 V.');

    var tail = stripUnsafe($('#f-aprs-tail').value).replace(/^\s+/, '');
    var cwText = stripUnsafe($('#f-cw-text').value);
    var digi = pm ? pm[1] : '';

    var boomOn = selectValue('.sensor-mode', 'data-mode') !== 'internal';
    var calSer = boomOn ? calSerial() : '';
    if (calSer && !calMatches()) bad('Download the sonde calibration first, or clear the serial field.');
    if (state.board === 'RSM4x2' && boomOn && !calMatches()) {
      bad('RSM4x2 with the sensor boom needs the factory calibration: enter the serial and download it.');
    }

    if (errors.length) return { errors: errors };

    var cfg = {
      radioEnablePA: $('#f-radio-pa') ? $('#f-radio-pa').checked : true,

      aprsEnable: $('#f-aprs-enable').checked,
      aprsSsid: ssid,
      aprsDigi: digi,
      aprsDigiSsid: digiSsid,
      aprsComment: tail.charAt(0) === ' ' ? tail : ' ' + tail,
      aprsRadioPower: ap,
      aprsCall: aprsCall,
      aprsFreqTable: [freq],
      aprsTimeSyncSeconds: Math.round(tx[0] * 60),

      rttyEnable: $('#f-rtty-enable').checked,
      rttyFrequencyMhz: rttyFreq,
      rttyBitDelay: Math.round(1000000 / baud),
      rttyBits: bits,
      rttyStopBits: stop,
      rttyRadioPower: rp,
      rttyTimeSyncSeconds: Math.round(tx[1] * 60),
      CALLSIGN: callsign,

      morseEnable: $('#f-cw-enable').checked,
      morseFrequencyMhz: cwFreq,
      morseUnitTime: Math.round(1200 / wpm),
      morseBeaconText: cwText,
      morseRadioPower: cp,
      morseTimeSyncSeconds: Math.round(tx[2] * 60),

      xdataPortMode: selectValue('.xdata-mode', 'data-mode') === '1' ? 1 : 0,
      sensorBoomEnable: boomOn,
      internalTempOffsetC: boomOn ? 0 : parseOffset(),
      ledMode: clampInt(selectValue('.led-mode', 'data-mode') || 1, 0, 2),
      gpsOperationMode: gnssOn ? (tracker ? 1 : 2) : 0,
      batteryVoltageOffset: vOff,
      gpsLat: lat,
      gpsLong: lon,
      gpsAlt: alt,
      batteryCutOffVoltage: cutoff,
      buttonMode: selectValue('.button-mode', 'data-mode') === '1' ? 1 : 0,
      aprsSymbolCode: state.symbol
    };

    if (boomOn && calMatches()) {
      Object.keys(state.cal.cal).forEach(function (k) { cfg[k] = state.cal.cal[k]; });
      cfg.sensorCalibrationMode = 2;
    }

    return { config: cfg };
  }


  var SERIAL_RE = /^[A-Z][A-Z0-9]{3,11}$/;

  function calSerial() {
    return stripUnsafe($('#f-sonde-serial').value).trim().toUpperCase();
  }

  function setCalStatus(en, itText, kind) {
    state.calMsg = en ? { en: en, it: itText || en, kind: kind || '' } : null;
    renderCalStatus();
  }

  function renderCalStatus() {
    var el = $('#cal-status');
    if (!el) return;
    var m = state.calMsg;
    el.className = 'cal-status' + (m && m.kind ? ' ' + m.kind : '');
    el.textContent = m ? (state.lang === 'it' ? m.it : m.en) : '';
    var box = el.closest('.o-cal');
    if (box) box.classList.toggle('has-status', !!m);
  }

  function num3(v) {
    v = Number(v);
    return isFinite(v) ? String(Math.round(v * 1000) / 1000) : '?';
  }

  function calMatches() {
    return !!(state.cal && state.cal.requested === calSerial());
  }

  function fetchCalibration() {
    var s = calSerial();
    if (!SERIAL_RE.test(s)) {
      toast('Invalid sonde serial (example: W4051156).', 'err');
      setCalStatus('Invalid sonde serial (example: W4051156).', 'Seriale sonda non valido (esempio: W4051156).', 'err');
      return;
    }
    var btn = $('#btn-cal-fetch');
    btn.disabled = true;
    state.cal = null;
    setCalStatus('Downloading from SondeHub... this can take a few seconds.',
                 'Download da SondeHub in corso... pu\u00f2 richiedere qualche secondo.', '');

    var headers = {};
    if (state.auth) headers['X-NFW-Auth'] = state.auth;
    fetch('/api/sonde_cal/' + encodeURIComponent(s), { cache: 'no-store', headers: headers })
      .then(function (r) {
        return r.json().then(function (j) { return { status: r.status, body: j }; },
                             function () { return { status: r.status, body: { ok: false } }; });
      })
      .then(function (res) {
        var b = res.body || {};
        if (res.status === 401 && b.need_verification) {
          clearAuth();
          openModal();
          setCalStatus('Human verification required: solve the sum, then press Download again.',
                       'Verifica umana richiesta: risolvi la somma, poi premi di nuovo Scarica.', 'err');
          return;
        }
        if (!b.ok || !b.cal) throw new Error(b.error || 'Calibration download failed.');
        state.cal = { requested: s, serial: String(b.serial || s), cal: b.cal, cached: !!b.cached, fetched: b.fetched };
        var c = b.cal;
        var sum = 'refR ' + num3(c.factoryRefResistorLow) + '/' + num3(c.factoryRefResistorHigh) +
                  ' \u03a9, calT ' + num3(c.factoryCalT) + ', calTU ' + num3(c.factoryCalTU);
        setCalStatus('Calibration loaded for ' + state.cal.serial + ' (' + sum + ')' +
                       (b.cached ? ' - cached copy, SondeHub unreachable.' : '.'),
                     'Calibrazione caricata per ' + state.cal.serial + ' (' + sum + ')' +
                       (b.cached ? ' - copia in cache, SondeHub non raggiungibile.' : '.'), 'ok');
        selectSeg('.sensor-mode', 'boom', 'data-mode');
        syncSensorPanels();
      })
      .catch(function (e) {
        var msg = (e && e.message) || 'Calibration download failed.';
        setCalStatus(msg, msg, 'err');
        toast(msg, 'err');
      })
      .then(function () { btn.disabled = false; });
  }

  function clearCalibration() {
    state.cal = null;
    $('#f-sonde-serial').value = '';
    setCalStatus('', '', '');
  }

  function wireCalibration() {
    var input = $('#f-sonde-serial');
    if (!input) return;
    input.addEventListener('input', function () {
      var pos = input.selectionStart;
      input.value = input.value.toUpperCase().replace(/[^A-Z0-9]/g, '');
      try { input.setSelectionRange(pos, pos); } catch (e) {  }
      if (state.cal && !calMatches()) {
        state.cal = null;
        setCalStatus('', '', '');
      }
    });
    input.addEventListener('keydown', function (ev) { if (ev.key === 'Enter') fetchCalibration(); });
    $('#btn-cal-fetch').addEventListener('click', fetchCalibration);
    $('#btn-cal-clear').addEventListener('click', clearCalibration);
  }

  function selectBoard(board) {
    state.board = board;
    $$('.board-card').forEach(function (card) {
      var on = card.getAttribute('data-board') === board;
      card.classList.toggle('active', on);
      card.setAttribute('aria-checked', on ? 'true' : 'false');
    });
    var label = $('#modal-board');
    if (label) label.textContent = board;
    syncFlashButton();
  }

  function syncFlashButton() {
    var flash = $('#btn-flash');
    if (!flash) return;
    var supported = !!(window.nfwFlashBoardSupported && window.nfwFlashBoardSupported(state.board));
    flash.disabled = !(state.binUrl && supported && !state.flashing && !state.uploading);
  }

  function authValid() {
    return !!(state.auth && state.authExp > (Date.now() / 1000));
  }

  function setAuth(auth, expiresIn) {
    state.auth = auth;
    state.authExp = Date.now() / 1000 + Number(expiresIn || 0);
    sessionStorage.setItem('nfwAuth', auth);
    sessionStorage.setItem('nfwAuthExp', String(Math.floor(state.authExp)));
  }

  function clearAuth() {
    state.auth = null;
    state.authExp = 0;
    sessionStorage.removeItem('nfwAuth');
    sessionStorage.removeItem('nfwAuthExp');
  }

  function showChallenge() {
    $('#verify-box').classList.remove('hidden');
    $('#verify-ok').classList.add('hidden');
    refreshChallenge();
  }

  function showVerified() {
    $('#verify-box').classList.add('hidden');
    $('#verify-ok').classList.remove('hidden');
    $('#verify-msg').textContent = '';
  }

  function loadChallenge() {
    state.challengeToken = null;
    $('#math-input').value = '';
    $('#math-question').textContent = '\u2026 =';
    return fetch('/api/challenge', { cache: 'no-store' })
      .then(function (r) { return r.json(); })
      .then(function (j) {
        if (j && j.ok) {
          state.challengeToken = j.token;
          $('#math-question').textContent = (j.question || (j.a + ' + ' + j.b)) + ' =';
        } else {
          $('#verify-msg').textContent = tr((j && j.error) || 'Could not load sum.');
        }
      })
      .catch(function () { $('#verify-msg').textContent = tr('Could not load sum.'); });
  }

  function refreshChallenge() {
    $('#verify-msg').textContent = '';
    return loadChallenge();
  }

  function verifyChallenge() {
    var input = $('#math-input');
    var answer = input.value.trim();
    if (!state.challengeToken) {
      $('#verify-msg').textContent = tr('Could not load sum.');
      refreshChallenge();
      return;
    }
    if (!answer) {
      $('#verify-msg').textContent = tr('Type the answer to the sum above.');
      input.focus();
      return;
    }
    $('#math-submit').disabled = true;
    fetch('/api/verify', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ token: state.challengeToken, answer: answer })
    })
      .then(function (r) {
        return r.json().then(function (j) { return { status: r.status, body: j }; },
                             function () { return { status: r.status, body: { ok: false } }; });
      })
      .then(function (res) {
        if (res.status === 200 && res.body.ok) {
          setAuth(res.body.auth, res.body.expires_in);
          showVerified();
          toast('Verified. Build unlocked.', 'ok');
        } else {
          var msg = (res.body && res.body.error) || 'Incorrect answer.';
          return loadChallenge().then(function () {
            $('#verify-msg').textContent = tr(msg);
            input.focus();
          });
        }
      })
      .catch(function () { $('#verify-msg').textContent = tr('Verification failed. Try again.'); })
      .then(function () { $('#math-submit').disabled = false; });
  }

  function openModal() {
    $('#flash-modal').classList.remove('hidden');
    $('#modal-board').textContent = state.board;
    if (authValid()) {
      showVerified();
    } else {
      showChallenge();
    }
    syncFlashButton();
    setTimeout(function () {
      if (!authValid() && !$('#verify-box').classList.contains('hidden')) $('#math-input').focus();
      else $('#modal-close').focus();
    }, 20);
  }

  function closeModal() {
    $('#flash-modal').classList.add('hidden');
    $('#btn-open-flash').focus();
  }

  function setStatus(text, kind) {
    var el = $('#build-status');
    el.removeAttribute('data-i18n');
    el.textContent = tr(text);
    el.className = 'modal-status' + (kind ? ' ' + kind : '');
  }

  function appendLog(lines, kind) {
    var log = $('#build-log');
    if (!lines || !lines.length) return;
    lines.forEach(function (line) {
      var span = document.createElement('span');
      if (kind) span.className = kind;
      span.textContent = line + '\n';
      log.appendChild(span);
    });
    log.scrollTop = log.scrollHeight;
  }

  function setBar(which, pct, cls) {
    $('#' + which + '-bar').style.width = pct + '%';
    $('#' + which + '-progress').className = 'progress' + (cls ? ' ' + cls : '');
  }

  function fmtElapsed(ms) {
    var s = Math.max(0, Math.floor(ms / 1000));
    if (s < 60) return s + 's';
    return Math.floor(s / 60) + 'm ' + (s % 60 < 10 ? '0' : '') + (s % 60) + 's';
  }

  function startTicker() {
    if (state.ticker) return;
    state.ticker = setInterval(function () {
      var now = Date.now();
      if (state.building && state.buildPhase === 'running') $('#build-queue').textContent = fmtElapsed(now - state.tBuild);
      if (state.flashing) $('#flash-time').textContent = fmtElapsed(now - state.tFlash);
      if (!state.building && !state.flashing) stopTicker();
    }, 1000);
  }

  function stopTicker() {
    clearInterval(state.ticker);
    state.ticker = null;
  }

  function resetBuildUi() {
    $('#build-log').textContent = '';
    setBar('build', 0, '');
    setBar('flash', 0, '');
    $('#build-progress-text').textContent = '';
    $('#flash-progress-text').textContent = '';
    $('#build-queue').textContent = '';
    $('#flash-time').textContent = '';
    $('#btn-download').disabled = true;
    $('#btn-flash').disabled = true;
    state.jobId = null;
    state.binUrl = null;
    state.binName = null;
    state.logCount = 0;
  }

  function buildFirmware() {
    if (state.building || state.uploading) return;
    var result = readConfig();
    if (result.errors) {
      result.errors.slice(0, 4).forEach(function (e) { toast(e, 'err'); });
      return;
    }

    resetBuildUi();
    state.building = true;
    state.buildPhase = 'queued';
    state.tBuild = Date.now();
    startTicker();
    $('#btn-build').disabled = true;
    $('#btn-upload-bin').disabled = true;
    setStatus('Starting...');
    $('#build-progress-text').textContent = tr('Queued');
    setBar('build', 4, 'busy');

    fetch('/api/compile', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json', 'X-NFW-Auth': state.auth },
      body: JSON.stringify({ platform: state.board, config: result.config, serial: calMatches() ? state.cal.requested : '' })
    })
      .then(function (r) { return r.json().then(function (j) { return { status: r.status, body: j }; }); })
      .then(function (res) {
        if (res.status === 401 && res.body.need_verification) {
          clearAuth();
          showChallenge();
          setStatus('Verification required: solve the sum, then press Build again.', 'err');
          setBar('build', 0, '');
          $('#build-progress-text').textContent = '';
          state.building = false;
          $('#btn-build').disabled = false;
          $('#btn-upload-bin').disabled = false;
          if (!$('#verify-box').classList.contains('hidden')) $('#math-input').focus();
          return;
        }
        if (!res.body.ok) throw new Error(res.body.error || 'Build could not be queued.');
        state.jobId = res.body.job_id;
        setStatus('Queued.');
        $('#build-queue').textContent = res.body.queue_position > 0
          ? tr(res.body.queue_position + ' ahead') : tr('next');
        pollJob();
      })
      .catch(function (e) {
        state.building = false;
        $('#btn-build').disabled = false;
        $('#btn-upload-bin').disabled = false;
        setBar('build', 100, 'err');
        $('#build-progress-text').textContent = tr('Failed');
        setStatus(e.message || 'Build failed.', 'err');
        toast(e.message || 'Build failed.', 'err');
      });
  }

  function pollJob() {
    if (!state.jobId) return;
    clearTimeout(state.polling);
    fetch('/api/job/' + encodeURIComponent(state.jobId), { cache: 'no-store' })
      .then(function (r) { return r.json(); })
      .then(function (j) {
        if (!j.ok) throw new Error(j.error || 'Build job not found.');
        var count = (j.logs || []).length;
        appendLog((j.logs || []).slice(state.logCount || 0));
        state.logCount = count;

        if (j.status === 'queued') {
          state.buildPhase = 'queued';
          setStatus('Queued.');
          $('#build-progress-text').textContent = tr('Queued');
          $('#build-queue').textContent = j.queue_position > 0
            ? tr(j.queue_position + ' ahead') : tr('next');
          setBar('build', 4, 'busy');
          state.polling = setTimeout(pollJob, 1000);
        } else if (j.status === 'running') {
          if (state.buildPhase !== 'running') state.tBuild = Date.now();
          state.buildPhase = 'running';
          setStatus('Compiling...');
          $('#build-progress-text').textContent = tr('Compiling');
          $('#build-queue').textContent = fmtElapsed(Date.now() - state.tBuild);
          var byLog = 12 + count * 1.6;
          var byTime = 12 + ((Date.now() - state.tBuild) / 1000) * 0.6;
          setBar('build', Math.min(92, Math.round(Math.max(byLog, byTime))), 'busy');
          state.polling = setTimeout(pollJob, 1000);
        } else if (j.status === 'done') {
          state.building = false;
          $('#btn-build').disabled = false;
          $('#btn-upload-bin').disabled = false;
          setBar('build', 100, 'ok');
          $('#build-progress-text').textContent = tr('Done');
          $('#build-queue').textContent = state.buildPhase === 'running' ? fmtElapsed(Date.now() - state.tBuild) : '';
          state.binUrl = '/api/job/' + encodeURIComponent(state.jobId) + '/download';
          state.binName = j.bin_name || 'firmware.bin';
          $('#btn-download').disabled = false;
          syncFlashButton();
          setStatus('Build complete.', 'ok');
          appendLog([tr('Build finished: ' + (j.bin_name || 'firmware.bin'))], 'ok');
          toast('Build complete.', 'ok');
        } else if (j.status === 'error') {
          state.building = false;
          $('#btn-build').disabled = false;
          $('#btn-upload-bin').disabled = false;
          setBar('build', 100, 'err');
          $('#build-progress-text').textContent = tr('Failed');
          $('#build-queue').textContent = '';
          setStatus(j.error || 'Compile failed.', 'err');
          appendLog([tr(j.error || 'Compile failed.')], 'err');
          toast(j.error || 'Compile failed.', 'err');
        } else {
          state.polling = setTimeout(pollJob, 1200);
        }
      })
      .catch(function (e) {
        if (!state.building) return;
        state.polling = setTimeout(pollJob, 1500);
        setStatus('Reconnecting...');
      });
  }

  var FLASH_PHASES = {
    'Erasing FLASH': [0, 15, 'Erasing'],
    'Writing FLASH': [15, 70, 'Writing'],
    'Verifying FLASH': [70, 100, 'Verifying']
  };

  function flashProgress(p) {
    var ph = p && FLASH_PHASES[p.phase];
    if (!ph || !isFinite(p.percent)) return;
    var pct = ph[0] + (ph[1] - ph[0]) * (p.percent / 100);
    setBar('flash', Math.max(3, Math.round(pct)), '');
    $('#flash-progress-text').textContent = tr(ph[2]) + ' ' + Math.round(p.percent) + '%';
  }

  function finishFlash(ok) {
    if (!state.flashing) return;
    state.flashing = false;
    $('#flash-time').textContent = fmtElapsed(Date.now() - state.tFlash);
    setBar('flash', 100, ok ? 'ok' : 'err');
    $('#flash-progress-text').textContent = tr(ok ? 'Done' : 'Failed');
    $('#btn-upload-bin').disabled = false;
    syncFlashButton();
  }

  function uploadBinFile(file) {
    if (!file || state.uploading || state.building || state.flashing) return;
    if (!/\.bin$/i.test(file.name || '')) {
      setStatus('Choose a .bin file.', 'err');
      toast('Choose a .bin file.', 'err');
      return;
    }
    if (!file.size) {
      setStatus('The .bin file is empty.', 'err');
      toast('The .bin file is empty.', 'err');
      return;
    }

    resetBuildUi();
    state.uploading = true;
    $('#btn-build').disabled = true;
    $('#btn-upload-bin').disabled = true;
    $('#btn-flash').disabled = true;
    setStatus('Uploading ' + file.name + '...');
    $('#build-progress-text').textContent = tr('Uploading');
    setBar('build', 35, 'busy');

    var fd = new FormData();
    fd.append('file', file, file.name);
    var headers = {};
    if (state.auth) headers['X-NFW-Auth'] = state.auth;

    fetch('/api/bin/import', { method: 'POST', headers: headers, body: fd })
      .then(function (r) {
        return r.json().then(function (j) { return { status: r.status, body: j }; },
                             function () { return { status: r.status, body: { ok: false, error: 'Upload failed.' } }; });
      })
      .then(function (res) {
        var b = res.body || {};
        if (res.status === 401 && b.need_verification) {
          clearAuth();
          state.uploading = false;
          showChallenge();
          $('#btn-build').disabled = false;
          $('#btn-upload-bin').disabled = false;
          setBar('build', 0, '');
          $('#build-progress-text').textContent = '';
          setStatus('Verification required: solve the sum, then upload again.', 'err');
          $('#math-input').focus();
          return;
        }
        if (!b.ok || !b.bin_url) throw new Error(b.error || 'Upload failed.');
        state.uploading = false;
        state.binUrl = b.bin_url;
        state.binName = b.original_name || file.name;
        setBar('build', 100, 'ok');
        $('#build-progress-text').textContent = tr('Uploaded');
        $('#build-queue').textContent = '';
        $('#btn-build').disabled = false;
        $('#btn-upload-bin').disabled = false;
        $('#btn-download').disabled = false;
        syncFlashButton();
        setStatus('BIN loaded: ' + file.name + '. Ready to flash.', 'ok');
        appendLog([tr('Uploaded firmware: ' + file.name + ' (' + file.size + ' bytes)')], 'ok');
        toast('BIN loaded: ' + file.name, 'ok');
      })
      .catch(function (e) {
        state.uploading = false;
        $('#btn-build').disabled = false;
        $('#btn-upload-bin').disabled = false;
        setBar('build', 100, 'err');
        $('#build-progress-text').textContent = tr('Failed');
        var msg = e && e.message ? e.message : 'Upload failed.';
        setStatus(msg, 'err');
        toast(msg, 'err');
      });
  }

  function flashFirmware() {
    if (!state.binUrl || state.flashing || state.uploading) return;
    if (typeof window.nfwFlash !== 'function') {
      toast('USB flasher is still loading, try again in a second.', 'err');
      return;
    }
    var log = $('#build-log');
    $('#btn-flash').disabled = true;
    $('#btn-upload-bin').disabled = true;
    state.flashing = true;
    state.tFlash = Date.now();
    startTicker();
    setBar('flash', 3, 'busy');
    $('#flash-progress-text').textContent = tr('Connecting');
    $('#flash-time').textContent = '0s';
    setStatus('Starting...');
    window.nfwFlash({
      platform: state.board,
      binUrl: state.binUrl,
      logEl: log,
      onProgress: flashProgress,
      onState: function (text, kind) {
        setStatus(text, kind === 'err' ? 'err' : (kind === 'ok' ? 'ok' : null));
        if (kind === 'err') { toast(text, 'err'); finishFlash(false); return; }
        if (kind === 'ok') { finishFlash(true); return; }
        if (/unlock/i.test(text)) {
          $('#flash-progress-text').textContent = tr('Unlocking');
          setBar('flash', 3, 'busy');
        } else if (/reset/i.test(text)) {
          $('#flash-progress-text').textContent = tr('Resetting');
          setBar('flash', 100, 'busy');
        }
      }
    }).catch(function (e) {
      var msg = e && e.message ? e.message : String(e);
      finishFlash(false);
      setStatus(msg, 'err');
      appendLog([tr(msg)], 'err');
      toast(msg, 'err');
    });
  }

  var SYMBOLS = [
    { c: 'O', en: 'Balloon', it: 'Pallone',
      px: ['..####..', '.######.', '.######.', '.######.', '..####..', '...##...', '...##...', '..####..'] },
    { c: '_', en: 'Weather station', it: 'Stazione meteo',
      px: ['........', '..###...', '.#####..', '#######.', '########', '########', '.######.', '........'] },
    { c: '-', en: 'House', it: 'Casa',
      px: ['...##...', '..####..', '.######.', '########', '.#....#.', '.#.##.#.', '.#.##.#.', '.######.'] },
    { c: '>', en: 'Car', it: 'Auto',
      px: ['........', '..####..', '.######.', '########', '########', '########', '.##..##.', '........'] },
    { c: '[', en: 'Person', it: 'Persona',
      px: ['..####..', '..####..', '...##...', '.######.', '#.####.#', '..####..', '..#..#..', '.##..##.'] },
    { c: 'k', en: 'Truck', it: 'Camion',
      px: ['........', '#####...', '#####...', '#####.##', '########', '########', '.#..#.#.', '........'] },
    { c: 'Y', en: 'Yacht', it: 'Barca a vela',
      px: ['...#....', '...##...', '...###..', '...####.', '...#####', '...#....', '########', '.######.'] },
    { c: '^', en: 'Aircraft', it: 'Aereo',
      px: ['...##...', '...##...', '...##...', '########', '########', '...##...', '..####..', '........'] },
    { c: 'X', en: 'Helicopter', it: 'Elicottero',
      px: ['########', '...##...', '..####..', '.######.', '######.#', '.#####.#', '..####..', '.######.'] },
    { c: 'r', en: 'Antenna', it: 'Antenna',
      px: ['#.....#.', '.#...#..', '..#.#...', '...#....', '...#....', '...#....', '..###...', '.#####..'] }
  ];

  function symbolSvg(px) {
    var ns = 'http://www.w3.org/2000/svg';
    var svg = document.createElementNS(ns, 'svg');
    svg.setAttribute('viewBox', '0 0 8 8');
    svg.setAttribute('aria-hidden', 'true');
    px.forEach(function (row, y) {
      for (var x = 0; x < 8; x++) {
        if (row.charAt(x) !== '#') continue;
        var r = document.createElementNS(ns, 'rect');
        r.setAttribute('x', x);
        r.setAttribute('y', y);
        r.setAttribute('width', 1);
        r.setAttribute('height', 1);
        svg.appendChild(r);
      }
    });
    return svg;
  }

  function symbolLabel(s) { return state.lang === 'it' ? s.it : s.en; }

  function refreshSymbolLabels() {
    $$('.sym').forEach(function (b) {
      var s = SYMBOLS.filter(function (x) { return x.c === b.getAttribute('data-code'); })[0];
      if (!s) return;
      b.title = symbolLabel(s);
      b.setAttribute('aria-label', symbolLabel(s));
    });
    var cur = SYMBOLS.filter(function (x) { return x.c === state.symbol; })[0];
    var name = $('#sym-name');
    if (name) name.textContent = cur ? symbolLabel(cur) + '  /' + cur.c : '/' + state.symbol;
  }

  function selectSymbol(code) {
    state.symbol = code;
    $$('.sym').forEach(function (b) {
      var on = b.getAttribute('data-code') === code;
      b.classList.toggle('active', on);
      b.setAttribute('aria-checked', on ? 'true' : 'false');
    });
    refreshSymbolLabels();
  }

  function buildSymbolPicker() {
    var grid = $('#sym-grid');
    if (!grid) return;
    SYMBOLS.forEach(function (s) {
      var b = document.createElement('button');
      b.type = 'button';
      b.className = 'sym';
      b.setAttribute('role', 'radio');
      b.setAttribute('data-code', s.c);
      b.appendChild(symbolSvg(s.px));
      b.addEventListener('click', function () { selectSymbol(s.c); });
      grid.appendChild(b);
    });
    selectSymbol(state.symbol);
  }

  var sections = ['basic', 'aprs', 'rtty', 'cw', 'other', 'flashing'];

  function scrollSpy() {
    var vh = window.innerHeight;
    var threshold = vh * 0.30;
    var current = 0;
    sections.forEach(function (id, i) {
      var sec = document.getElementById(id);
      if (!sec) return;
      if (sec.getBoundingClientRect().top <= threshold) current = i;
    });
    sections.forEach(function (id, i) {
      var item = $('.nav-item[data-target="' + id + '"]');
      if (!item) return;
      item.classList.toggle('active', i === current);
      item.classList.toggle('past', i < current);
    });
  }

  function scrollToSection(id) {
    var sec = document.getElementById(id);
    if (!sec) return;
    var r = sec.getBoundingClientRect();
    var y = Math.max(0, r.top + (window.scrollY || window.pageYOffset) - 2);
    window.scrollTo({ top: y, behavior: 'smooth' });
  }

  function wire() {
    $$('.lang').forEach(function (b) {
      b.addEventListener('click', function () { applyLanguage(b.getAttribute('data-lang')); });
    });

    $$('.board-card').forEach(function (card) {
      card.addEventListener('click', function () { selectBoard(card.getAttribute('data-board')); });
    });

    wireCalibration();
    wireOffset();
    wireBatteryFields();

    var groups = ['.tx-mode', '.xdata-mode', '.sensor-mode', '.gnss-mode', '.button-mode', '.led-mode'];
    groups.forEach(function (sel) {
      $$(sel).forEach(function (btn) {
        btn.addEventListener('click', function () {
          $$(sel).forEach(function (b) { b.classList.remove('active'); });
          btn.classList.add('active');
        });
      });
    });

    $$('.sensor-mode').forEach(function (b) { b.addEventListener('click', syncSensorPanels); });
    $$('.gnss-mode').forEach(function (b) { b.addEventListener('click', syncGnssPanels); });
    $$('.led-mode').forEach(function (b) { b.addEventListener('click', syncLedHelp); });
    syncGnssPanels();
    syncLedHelp();

    $$('.callsign-sync').forEach(function (input) {
      if (input.id === 'f-aprs-call') return;
      input.addEventListener('input', function () {
        var v = input.value.toUpperCase();
        input.value = v;
        $$('.callsign-sync').forEach(function (other) {
          if (other !== input && other.id !== 'f-aprs-call') other.value = v;
        });
      });
    });

    ['#f-rtty-call', '#f-cw-call', '#f-aprs-call', '#f-aprs-digi'].forEach(function (sel) {
      var el = $(sel);
      if (!el) return;
      el.addEventListener('input', function () {
        var pos = el.selectionStart;
        el.value = el.value.toUpperCase();
        try { el.setSelectionRange(pos, pos); } catch (e) {  }
      });
    });

    var numericFormat = [
      ['#f-aprs-min', function (v) { return String(clampInt(v, 0, 99)); }],
      ['#f-rtty-min', function (v) { return String(clampInt(v, 0, 99)); }],
      ['#f-cw-min', function (v) { return String(clampInt(v, 0, 99)); }],
      ['#f-cw-wpm', function (v) { return String(clampInt(v, 1, 99)); }],
      ['#f-aprs-power', function (v) { return String(clampInt(v, 0, 7)); }],
      ['#f-rtty-power', function (v) { return String(clampInt(v, 0, 7)); }],
      ['#f-cw-power', function (v) { return String(clampInt(v, 0, 7)); }],
      ['#f-aprs-ssid', function (v) { return String(clampInt(v, 0, 15)); }],
      ['#f-rtty-baud', function (v) { return String(clampInt(v, 10, 300)); }],
      ['#f-rtty-bits', function (v) { return String(clampInt(v, 0, 10)); }],
      ['#f-rtty-stop', function (v) { return String(clampNum(v, 0, 10)); }]
    ];
    numericFormat.forEach(function (pair) {
      var el = $(pair[0]);
      if (!el) return;
      if (pair[0].includes('freq')) return;
      el.addEventListener('blur', function () {
        if (el.value === '') return;
        el.value = pair[1](el.value);
      });
      el.addEventListener('change', function () {
        if (el.value === '') return;
        el.value = pair[1](el.value);
      });
    });

    function enforce(el, opts) {
      if (!el) return;
      opts = opts || {};
      el.addEventListener('input', function () {
        var v = el.value;
        if (opts.int && opts.max != null) {
          v = v.replace(/[^0-9-]/g, '');
          if (v.indexOf('-') > 0) v = v.replace(/-/g, '');
          if (opts.min === undefined || opts.min >= 0) v = v.replace(/-/g, '');
          if (v !== '') {
            var numv = parseInt(v, 10);
            if (isNaN(numv)) { el.value = ''; return; }
            if (opts.max != null && numv > opts.max) numv = opts.max;
            if (opts.min != null && numv < opts.min && v.length > 1) {  }
            v = String(numv);
            if (v.length > String(opts.max).length && opts.max >= 0) {
              v = String(opts.max);
            }
          }
          el.value = v;
          return;
        }
        if (opts.freq) {
          v = v.replace(/[^0-9.,]/g, '');
          if (v.length > 8) v = v.slice(0, 8);
          el.value = v;
          return;
        }
        if (opts.decimal2) {
          v = v.replace(/[^0-9.]/g, '');
          var p = v.split('.');
          if (p.length > 2) { v = p[0] + '.' + p.slice(1).join(''); p = v.split('.'); }
          if (p[0]) {
            if (p[0].length > 2) p[0] = p[0].slice(0,2);
            if (p[0] !== '' && parseInt(p[0],10) >= 100) p[0] = '99';
          }
          if (p[1]) p[1] = p[1].slice(0,2);
          el.value = p.length === 2 && p[1] !== '' ? (p[0] + '.' + p[1]) : (p[0] || '');
          return;
        }
      });
    }

    enforce($('#f-aprs-min'), {int:true, min:0, max:99});
    enforce($('#f-rtty-min'), {int:true, min:0, max:99});
    enforce($('#f-cw-min'), {int:true, min:0, max:99});
    enforce($('#f-cw-wpm'), {int:true, min:1, max:99});
    enforce($('#f-aprs-ssid'), {int:true, min:0, max:15});
    enforce($('#f-aprs-power'), {int:true, min:0, max:7});
    enforce($('#f-rtty-power'), {int:true, min:0, max:7});
    enforce($('#f-cw-power'), {int:true, min:0, max:7});
    enforce($('#f-rtty-bits'), {int:true, min:0, max:10});
    enforce($('#f-rtty-stop'), {int:true, min:0, max:10});
    enforce($('#f-rtty-baud'), {int:true, min:10, max:300});
    function wireFreq(sel) {
      var el = $(sel);
      if (!el) return;
      el.addEventListener('input', function () {
        var raw = el.value;
        var caret = el.selectionStart == null ? raw.length : el.selectionStart;
        var out = '', newCaret = 0, sep = false, ints = 0, decs = 0;
        for (var i = 0; i <= raw.length; i++) {
          if (i === caret) newCaret = out.length;
          if (i === raw.length) break;
          var ch = raw.charAt(i);
          if (ch >= '0' && ch <= '9') {
            if (sep) { if (decs < 3) { out += ch; decs++; } }
            else if (ints < 3) { out += ch; ints++; }
          } else if ((ch === '.' || ch === ',') && !sep) {
            out += '.';
            sep = true;
          }
        }
        if (out !== raw) {
          el.value = out;
          try { el.setSelectionRange(newCaret, newCaret); } catch (e) {  }
        }
      });
      el.addEventListener('blur', function () {
        var v = parseFloat(el.value.replace(',', '.'));
        el.value = isFinite(v) ? fmtFreq(v) : '';
      });
    }
    wireFreq('#f-aprs-freq');
    wireFreq('#f-rtty-freq');
    wireFreq('#f-cw-freq');



    function wireCoord(sel, maxInt, limit) {
      var el = $(sel);
      if (!el) return;
      el.addEventListener('input', function () {
        var raw = el.value;
        var caret = el.selectionStart == null ? raw.length : el.selectionStart;
        var out = '', newCaret = 0, sep = false, ints = 0, decs = 0;
        for (var i = 0; i <= raw.length; i++) {
          if (i === caret) newCaret = out.length;
          if (i === raw.length) break;
          var ch = raw.charAt(i);
          if (ch === '-') {
            if (out === '') out = '-';
          } else if (ch >= '0' && ch <= '9') {
            if (sep) { if (decs < 4) { out += ch; decs++; } }
            else if (ints < maxInt) { out += ch; ints++; }
          } else if ((ch === '.' || ch === ',') && !sep) {
            if (ints === 0) { out += '0'; ints = 1; }
            out += '.';
            sep = true;
          }
        }
        if (out !== raw) {
          el.value = out;
          try { el.setSelectionRange(newCaret, newCaret); } catch (e) {  }
        }
      });
      el.addEventListener('blur', function () {
        var v = parseFloat(el.value);
        el.value = clampNum(isFinite(v) ? v : 0, -limit, limit).toFixed(4);
      });
      el.addEventListener('focus', function () {
        setTimeout(function () { el.select(); }, 0);
      });
    }
    wireCoord('#f-gps-lat', 2, 90);
    wireCoord('#f-gps-lon', 3, 180);

    var altEl = $('#f-gps-alt');
    if (altEl) {
      altEl.addEventListener('input', function () {
        var raw = altEl.value, out = '', digits = 0;
        for (var i = 0; i < raw.length; i++) {
          var ch = raw.charAt(i);
          if (ch === '-') { if (out === '') out = '-'; }
          else if (ch >= '0' && ch <= '9' && digits < 5) { out += ch; digits++; }
        }
        if (out !== raw) altEl.value = out;
      });
      altEl.addEventListener('blur', function () {
        var v = parseInt(altEl.value, 10);
        altEl.value = String(clampInt(isFinite(v) ? v : 0, -500, 50000));
      });
      altEl.addEventListener('focus', function () { setTimeout(function () { altEl.select(); }, 0); });
    }

    var tailEl = $('#f-aprs-tail');
    if (tailEl) tailEl.addEventListener('input', updateTailCount);
    updateTailCount();

    $$('.nav a[href^="#"]').forEach(function (a) {
      a.addEventListener('click', function (e) {
        var id = a.getAttribute('href').slice(1);
        if (!document.getElementById(id)) return;
        e.preventDefault();
        scrollToSection(id);
      });
    });

    $('#btn-open-flash').addEventListener('click', openModal);
    $('#modal-close').addEventListener('click', closeModal);
    $('#flash-modal').addEventListener('click', function (e) {
      if (e.target === $('#flash-modal')) closeModal();
    });
    document.addEventListener('keydown', function (e) {
      if (e.key === 'Escape' && !$('#flash-modal').classList.contains('hidden')) closeModal();
    });

    $('#math-refresh').addEventListener('click', function () {
      refreshChallenge();
      $('#math-input').focus();
    });
    $('#math-submit').addEventListener('click', verifyChallenge);
    $('#math-input').addEventListener('input', function () {
      var el = $('#math-input');
      el.value = el.value.replace(/[^0-9]/g, '').slice(0, 3);
    });
    $('#math-input').addEventListener('keydown', function (e) {
      if (e.key === 'Enter') verifyChallenge();
    });

    $('#btn-build').addEventListener('click', buildFirmware);
    $('#btn-flash').addEventListener('click', flashFirmware);
    $('#btn-upload-bin').addEventListener('click', function () {
      if (state.uploading || state.building || state.flashing) return;
      var input = $('#bin-file');
      input.value = '';
      input.click();
    });
    $('#bin-file').addEventListener('change', function () {
      var file = this.files && this.files[0];
      if (file) uploadBinFile(file);
    });
    $('#btn-download').addEventListener('click', function () {
      if (!state.binUrl) return;
      var a = document.createElement('a');
      a.href = state.binUrl;
      a.download = state.binName || '';
      document.body.appendChild(a);
      a.click();
      a.remove();
    });

    window.addEventListener('scroll', scrollSpy, { passive: true });
    window.addEventListener('resize', scrollSpy);
  }

  document.addEventListener('DOMContentLoaded', function () {
    captureEnglish();
    wire();
    buildSymbolPicker();
    applyLanguage(state.lang);
    selectBoard('RSM4x4');
    loadConfig();
    scrollSpy();

    if (document.fonts && document.fonts.ready) {
      document.fonts.ready.then(function () { fitTexts(); scrollSpy(); });
    }

    window.addEventListener('nfw-flasher-ready', function () {
      syncFlashButton();
    });
  });
})();
