import WebStlink from './vendor/webstlink/webstlink.js';
import * as libstlink from './vendor/webstlink/lib/package.js';

const FLASH_BASE = 0x08000000;

const NFW_FLASHER_NAME  = 'RS41-VCK Builder Flasher';
const NFW_FLASHER_BUILD = 'v.1def';
const NFW_FLASHER_ID    = NFW_FLASHER_NAME + ' ' + NFW_FLASHER_BUILD;

const BOARD_MCU = {
  RSM4x2: ['STM32F100'],
  RSM4x1: ['STM32F100'],
  RSM4x4: ['STM32L412', 'STM32L4'],
  RSM4x5: ['STM32L412', 'STM32L4'],
};

function boardSupportedInBrowser(platform) {
  return platform in BOARD_MCU;
}

const sleep = ms => new Promise(r => setTimeout(r, ms));

const errText = e => ((e && e.message) ? e.message : String(e));

async function detectSonde(stlink, logger) {
  try {
    return await stlink.detect_cpu([], null);
  } catch (first) {
    logger.warning('Could not identify the sonde on the first try (' + errText(first)
      + '). Retrying with the sonde held in reset...');
    try {
      await stlink.connect_under_reset();
      return await stlink.detect_cpu([], null);
    } catch (second) {
      const err = new Error('Could not identify the MCU over SWD, with the sonde running and with it '
        + 'held in reset. Check the ST-Link wiring (SWDIO, SWCLK, GND, and NRST if your adapter has '
        + 'it) and that the sonde is powered. (' + errText(first) + ' / then ' + errText(second) + ')');
      err.cause = first;
      throw err;
    }
  }
}

async function flashFirmware({ platform, binUrl, logEl, onState, onProgress }) {
  const state = (t, k) => { if (onState) onState(t, k || 'info'); };

  if (!('usb' in navigator)) {
    throw new Error('WebUSB is not available in this browser. Use desktop Chrome, Edge or Opera.');
  }
  if (!boardSupportedInBrowser(platform)) {
    throw new Error('Browser flashing is not available for board "' + platform + '". Use OpenOCD or '
      + 'STM32CubeProgrammer - see the flashing guide.');
  }

  state('Downloading firmware...');
  const resp = await fetch(binUrl);
  if (!resp.ok) throw new Error('Could not fetch the compiled firmware (' + resp.status + ').');
  const data = new Uint8Array(await resp.arrayBuffer());
  if (!data.length) throw new Error('The compiled firmware is empty.');

  if (logEl) {
    logEl.replaceChildren();
    const banner = document.createElement('div');
    banner.textContent = NFW_FLASHER_ID;
    banner.className = 'info';
    logEl.appendChild(banner);
  }
  const logger = new libstlink.Logger(2, logEl || null);
  logger.onProgress = onProgress || null;

  state('Select your ST-Link...');
  let device;
  try {
    device = await navigator.usb.requestDevice({ filters: libstlink.usb.filters });
  } catch (e) {
    if (e && e.name === 'NotFoundError') {
      const err = new Error('No ST-Link selected. If it was already there, try again and pick it. '
        + 'If the picker was empty, your OS is not giving the browser access yet: open '
        + '"First-time setup" below (Zadig/WinUSB on Windows, a udev rule on Linux), then reconnect the '
        + 'ST-Link. As an alternative you can flash with a desktop tool (see the flashing guide, Method D).');
      err.openSetup = true;
      throw err;
    }
    throw e;
  }

  const wanted = BOARD_MCU[platform];

  let unlockAttempted = false;
  for (let pass = 1; pass <= 2; pass++) {
    const stlink = new WebStlink(logger);
    state(pass === 1 ? 'Connecting...' : 'Reconnecting...');
    await stlink.attach(device, logger);
    let didUnlock = false;
    try {
      state('Detecting sonde...');
      const info = await detectSonde(stlink, logger);

      const types = (stlink._mcus || []).map(m => m.type).join('/');
      if (!wanted.some(w => types.indexOf(w) !== -1)) {
        throw new Error('The connected MCU (' + (types || 'unknown') + ') does not match the selected board '
          + platform + '. Pick the board that matches your sonde.');
      }

      const drv = stlink._driver;
      const prot = (drv && typeof drv.read_protection === 'function')
        ? await drv.read_protection() : null;

      if (prot && prot.level2) {
        throw new Error('This MCU is at RDP level 2, which is permanent. It cannot be unlocked by any tool.');
      }
      if (prot && (prot.rdp_locked || prot.wrp_active) && !unlockAttempted) {
        state('Sonde locked. Unlocking...');
        unlockAttempted = true;
        await drv.unlock_option_bytes();
        try {
          await stlink._stlink.drive_nrst('pulse');
        } catch (e) {
          logger.warning('Could not pulse NRST after unlocking (' + errText(e) + '). If the sonde '
            + 'still reports as protected, power-cycle it and flash again.');
        }
        logger.info('Sonde unlocked and erased successfully (read-out + write protection cleared).');
        didUnlock = true;
      } else if (prot && (prot.rdp_locked || prot.wrp_active)) {
        throw new Error('The sonde is still protected after the unlock attempt (read-out protection '
          + (prot.rdp_locked ? 'ON' : 'off') + ', write protection ' + (prot.wrp_active ? 'ON' : 'off')
          + '). Power-cycle the sonde and try again, or clear it with STM32CubeProgrammer - see the '
          + 'flashing guide.');
      }

      if (!didUnlock) {
        if (info && info.flash_size_unknown) {
          throw new Error('The sonde reports no readable flash size, but its protection registers read '
            + 'as unlocked. Refusing to flash a part of unknown size. Power-cycle the sonde and try '
            + 'again, or use STM32CubeProgrammer - see the flashing guide.');
        }
        state('Flashing ' + data.length + ' bytes...');
        await stlink.halt();
        await stlink.flash(FLASH_BASE, data);
        state('Resetting sonde...');
        try { await stlink.reset(false); } catch (e) {  }
        logger.info('Flash complete and verified. The sonde has been reset and should be running the new firmware.');
        state('Done. Flashed and verified.', 'ok');
        return;
      }
    } finally {
      try { await stlink.detach(); } catch (e) {  }
    }
    state('Unlocked. Reconnecting...');
    await sleep(1500);
  }
  throw new Error('The sonde was unlocked and erased, but could not be re-attached automatically to flash it. '
    + 'Power-cycle the sonde (and reconnect the ST-Link if needed), then click Flash again - it is now an open MCU.');
}

console.warn(NFW_FLASHER_ID + ' ready');

window.nfwFlash = flashFirmware;
window.nfwFlashBoardSupported = boardSupportedInBrowser;
window.nfwFlasherBuild = NFW_FLASHER_BUILD;
window.nfwFlasherId = NFW_FLASHER_ID;
window.dispatchEvent(new Event('nfw-flasher-ready'));
