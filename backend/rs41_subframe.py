#!/usr/bin/env python
import base64
import codecs
import json
import math
import struct
import requests


class RS41Subframe(object):
    def __init__(self, filename=None, raw_bytes=None):
        self.data = {}
        self.raw_data = b''

        if filename:
            with open(filename, 'rb') as _f:
                self.raw_data = _f.read()
        if raw_bytes:
            self.raw_data = raw_bytes
        if (filename is None) and (raw_bytes is None):
            raise IOError("Either a filename, or raw_bytes must be provided!")
        if (len(self.raw_data) != 800) and (len(self.raw_data) != 816):
            raise IOError("Subframe data must be either 800 or 816 bytes in length!")

        self.parse_subframe()

    def parse_subframe(self):
        self.data['serial'] = self.extract_string(0x00D, 8).rstrip(b'\x00').decode(errors='replace')
        self.data['firmwareVersion'] = self.extract_uint32(0x015)
        self.data['refResistorLow']  = self.extract_float(0x03D)
        self.data['refResistorHigh'] = self.extract_float(0x041)
        self.data['refCapLow']  = self.extract_float(0x045)
        self.data['refCapHigh'] = self.extract_float(0x049)
        self.data['taylorT']  = self.extract_float_array(0x04D, 3)
        self.data['calT']     = self.extract_float(0x059)
        self.data['polyT']    = self.extract_float_array(0x05D, 6)
        self.data['calibU']   = self.extract_float_array(0x075, 2)
        self.data['matrixU']  = self.extract_float_array(0x07D, 42)
        self.data['taylorTU'] = self.extract_float_array(0x125, 3)
        self.data['calTU']    = self.extract_float(0x131)
        self.data['polyTrh']  = self.extract_float_array(0x135, 6)
        self.data['cpuTempSensorVoltageAt25deg'] = self.extract_float(0x255)
        self.data['variant']            = self.extract_string(0x218, 10).rstrip(b'\x00').decode(errors='replace')
        self.data['mainboard_version']  = self.extract_string(0x222, 10).rstrip(b'\x00').decode(errors='replace')
        self.data['mainboard_serial']   = self.extract_string(0x22C, 9).rstrip(b'\x00').decode(errors='replace')

    def extract_uint32(self, address):
        return struct.unpack('<I', self.raw_data[address:address + 4])[0]

    def extract_float(self, address):
        return struct.unpack('<f', self.raw_data[address:address + 4])[0]

    def extract_float_array(self, address, x):
        return list(struct.unpack('<' + 'f' * x, self.raw_data[address:address + 4 * x]))

    def extract_string(self, address, length):
        return struct.unpack('<' + str(length) + 's', self.raw_data[address:address + length])[0]


def download_subframe_data(serial, timeout=20, max_bytes=48 * 1024 * 1024):











    url = "https://api.v2.sondehub.org/sonde/" + serial
    with requests.get(url, timeout=timeout, stream=True) as r:
        r.raise_for_status()
        dec = codecs.getincrementaldecoder('utf-8')()
        jd = json.JSONDecoder()
        buf = ''
        scanned = 0
        for chunk in r.iter_content(65536):
            scanned += len(chunk)
            if scanned > max_bytes:
                break
            buf += dec.decode(chunk)
            while True:
                i, n = 0, len(buf)
                while i < n and buf[i] in ' \t\r\n,[':
                    i += 1
                if i:
                    buf = buf[i:]
                if not buf or buf[0] == ']':
                    break
                try:
                    obj, end = jd.raw_decode(buf)
                except ValueError:
                    break
                buf = buf[end:]
                if isinstance(obj, dict) and 'rs41_subframe' in obj:
                    sub = base64.b64decode(obj['rs41_subframe'])
                    if len(sub) in (800, 816):
                        return (sub, obj)
    return (None, None)


def extract_firmware_cal(d):
    taylorT, polyT   = d['taylorT'],  d['polyT']
    taylorTU, polyTrh = d['taylorTU'], d['polyTrh']
    calibU = d['calibU']
    cpuV = d.get('cpuTempSensorVoltageAt25deg', 1.424)
    if not (isinstance(cpuV, (int, float)) and math.isfinite(cpuV) and 0.8 <= cpuV <= 2.2):
        cpuV = 1.424
    return {
        'factoryRefResistorLow':  d['refResistorLow'],
        'factoryRefResistorHigh': d['refResistorHigh'],
        'factoryRefCapLow':       d['refCapLow'],
        'factoryRefCapHigh':      d['refCapHigh'],
        'factoryTaylorT0': taylorT[0],
        'factoryTaylorT1': taylorT[1],
        'factoryTaylorT2': taylorT[2],
        'factoryCalT':     d['calT'],
        'factoryPolyT0':   polyT[0],
        'factoryPolyT1':   polyT[1],
        'factoryTaylorTU0': taylorTU[0],
        'factoryTaylorTU1': taylorTU[1],
        'factoryTaylorTU2': taylorTU[2],
        'factoryCalTU':     d['calTU'],
        'factoryPolyTrh0':  polyTrh[0],
        'factoryPolyTrh1':  polyTrh[1],
        'factoryCalibU0':   calibU[0],
        'factoryCalibU1':   calibU[1],
        'factoryMatrixU':   list(d['matrixU']),
        'cpuTempSensorVoltageAt25degC': cpuV,
    }


def _finite(*vals):
    return all(isinstance(v, (int, float)) and math.isfinite(v) for v in vals)


def validate_cal(d):

    try:
        rrl, rrh = d['refResistorLow'], d['refResistorHigh']
        rcl, rch = d['refCapLow'], d['refCapHigh']
        if not _finite(rrl, rrh, rcl, rch, d['calT'], d['calTU']):
            return (False, "Calibration data is not finite (corrupt subframe).")
        if not _finite(*d['taylorT'], *d['taylorTU'], *d['calibU']):
            return (False, "Calibration polynomials are not finite (corrupt subframe).")
        if len(d.get('matrixU', [])) != 42 or not _finite(*d['matrixU']):
            return (False, "Humidity matrix (matrixU) missing or not finite (corrupt subframe).")
        if not (600.0 <= rrl <= 900.0):
            return (False, f"refResistorLow {rrl:.1f} out of expected range (~750 Ohm).")
        if not (1000.0 <= rrh <= 1300.0):
            return (False, f"refResistorHigh {rrh:.1f} out of expected range (~1100 Ohm).")
        if not (-5.0 <= rcl <= 5.0):
            return (False, f"refCapLow {rcl:.1f} out of expected range (~0 pF).")
        if not (40.0 <= rch <= 55.0):
            return (False, f"refCapHigh {rch:.1f} out of expected range (~47 pF).")
        if not (0.5 <= d['calT'] <= 2.0):
            return (False, f"calT {d['calT']:.3f} out of expected range.")
        if not (30.0 <= d['calibU'][0] <= 60.0):
            return (False, f"calibU[0] {d['calibU'][0]:.2f} out of expected range.")
        return (True, "ok")
    except (KeyError, IndexError, TypeError):
        return (False, "Subframe is missing calibration fields.")
