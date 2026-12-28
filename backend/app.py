import os, re, json, uuid, shutil, threading, queue, subprocess, zipfile, secrets, time, sys, logging
from werkzeug.utils import secure_filename
import requests
from datetime import datetime
from pathlib import Path
from io import BytesIO
from flask import Flask, request, jsonify, send_file, send_from_directory

logging.basicConfig(
    format='%(asctime)s %(levelname)-8s %(message)s',
    datefmt='%H:%M:%S',
    level=logging.INFO,
    stream=sys.stdout,
    force=True,
)

app = Flask(__name__, static_folder='static', static_url_path='')

app.config['MAX_CONTENT_LENGTH'] = 50 * 1024 * 1024

app.config['SEND_FILE_MAX_AGE_DEFAULT'] = 0


@app.errorhandler(413)
def _too_large(e):
    return jsonify(ok=False, error='File is larger than the 50 MB upload limit. For source zips, '
                                   'zip only the firmware folder, without .git or build output.'), 413

MAX_QUEUE = 10

ALLOW_ZIP_UPLOAD = os.environ.get('ALLOW_ZIP_UPLOAD', '1').strip().lower() in ('1', 'true', 'yes', 'on')

ANALYTICS_HEAD = os.environ.get('ANALYTICS_HEAD', '').strip()

CHALLENGE_TTL = 300
AUTH_TTL      = 6 * 60 * 60
_challenges   = {}
_auth_tokens  = {}
_challenge_lock = threading.Lock()


def _purge_tokens():
    now = time.time()
    with _challenge_lock:
        for k in [k for k, v in _challenges.items() if v['e'] < now]:
            _challenges.pop(k, None)
        for k in [k for k, e in _auth_tokens.items() if e < now]:
            _auth_tokens.pop(k, None)


def _new_addition():
    return secrets.randbelow(19) + 2, secrets.randbelow(19) + 2


_verify_env = (os.environ.get('REQUIRE_VERIFICATION')
               or os.environ.get('REQUIRE_CAPTCHA')
               or '1')
REQUIRE_VERIFICATION = _verify_env.strip().lower() in ('1', 'true', 'yes', 'on')


def _is_verified():
    if not REQUIRE_VERIFICATION:
        return True
    tok = request.headers.get('X-NFW-Auth', '')
    with _challenge_lock:
        exp = _auth_tokens.get(tok)
    return bool(exp and exp >= time.time())


@app.after_request
def _security_headers(resp):
    resp.headers['X-Content-Type-Options'] = 'nosniff'
    resp.headers['X-Frame-Options'] = 'DENY'
    resp.headers['Referrer-Policy'] = 'no-referrer'
    ctype = (resp.headers.get('Content-Type') or '').split(';')[0].strip()
    if ctype in ('text/html', 'text/css', 'text/javascript', 'application/javascript'):
        resp.headers['Cache-Control'] = 'no-store, no-cache, must-revalidate, max-age=0'
        resp.headers['Pragma'] = 'no-cache'
    return resp


WORKSPACE = Path(os.environ.get('WORKSPACE_DIR', '/workspace'))
LOGS_DIR  = Path(os.environ.get('LOGS_DIR', '/logs'))

SUBFRAMES_DIR = LOGS_DIR / 'subframes'

REPOS_DIR  = WORKSPACE / 'repos'
SKETCH_DIR = WORKSPACE / 'sketch'
BUILD_DIR  = WORKSPACE / 'build'
TMP_DIR    = WORKSPACE / 'tmp'
SONDES_DIR = Path(os.environ.get('SONDES_DIR', str(WORKSPACE / 'sondes')))


GITHUB_REPO = 'https://github.com/Nevvman18/rs41-nfw'

FQBN = {
    'RSM4x2': 'STMicroelectronics:stm32:GenF1:pnum=GENERIC_F100C8TX,opt=oslto',
    'RSM4x4': 'STMicroelectronics:stm32:GenL4:pnum=GENERIC_L412RBTXP,opt=osstd',
}

jobs = {}
firmware_state = {'source': None, 'path': None, 'l412_installed': False, 'bin_path': None}

STATE_FILE = WORKSPACE / 'firmware_state.json'

APP_DIR = Path(__file__).resolve().parent

def _to_stored(p):
    if not p:
        return p
    pp = Path(p)
    for tag, base in (('app:', APP_DIR), ('ws:', WORKSPACE)):
        try:
            return tag + pp.resolve().relative_to(base.resolve()).as_posix()
        except (ValueError, OSError):
            continue
    return str(p)

def _from_stored(s):
    if not s:
        return s
    if s.startswith('app:'):
        return str(APP_DIR / s[4:])
    if s.startswith('ws:'):
        return str(WORKSPACE / s[3:])
    return s

def _save_state():
    try:
        STATE_FILE.write_text(json.dumps({
            'source':         firmware_state.get('source'),
            'path':           _to_stored(firmware_state.get('path')),
            'l412_installed': firmware_state.get('l412_installed', False),
            'bin_path':       _to_stored(firmware_state.get('bin_path')),
        }))
    except OSError:
        pass

def _load_state():
    try:
        d = json.loads(STATE_FILE.read_text())
    except (OSError, ValueError):
        return
    p = _from_stored(d.get('path'))
    if p and Path(p).exists():
        firmware_state.update(
            source=d.get('source'),
            path=p,
            l412_installed=bool(d.get('l412_installed', False)),
            bin_path=_from_stored(d.get('bin_path')),
        )
    else:
        firmware_state['path'] = None

compile_queue = queue.Queue()
queue_lock    = threading.Lock()
queue_order   = []


def get_stm32_core_path():
    for base in [Path.home() / '.arduino15', Path('/root/.arduino15')]:
        try:
            hw = base / 'packages' / 'STMicroelectronics' / 'hardware' / 'stm32'
            if hw.exists():
                versions = sorted(hw.iterdir())
                if versions:
                    return versions[-1]
        except (PermissionError, OSError):
            continue
    try:
        r = subprocess.run(['arduino-cli', 'config', 'dump', '--format', 'json'],
                           capture_output=True, text=True, timeout=10)
        cfg = json.loads(r.stdout)
        data_dir = (
            cfg.get('config', {}).get('directories', {}).get('data') or
            cfg.get('directories', {}).get('data') or
            cfg.get('data_dir') or
            '/root/.arduino15'
        )
        hw = Path(data_dir) / 'packages' / 'STMicroelectronics' / 'hardware' / 'stm32'
        if hw.exists():
            versions = sorted(hw.iterdir())
            if versions:
                return versions[-1]
    except Exception:
        pass
    return None


def install_l412_variant(repo_path: Path):
    core = get_stm32_core_path()
    if not core:
        return False, 'STM32 core not found'

    src = None
    boards_src = None
    for cand in [
        repo_path / 'fw' / 'arduino-ide_variant-files',
        Path(__file__).resolve().parent / 'fw' / 'arduino-ide_variant-files',
        Path(__file__).resolve().parent.parent / 'backend' / 'fw' / 'arduino-ide_variant-files',
    ]:
        vsrc = cand / 'variants' / 'STM32L4xx' / 'L412RB(I-T)xP'
        bsrc = cand / 'boards.txt'
        if vsrc.exists():
            src = vsrc
            if bsrc.exists():
                boards_src = bsrc
            break
    dst = core / 'variants' / 'STM32L4xx' / 'L412RB(I-T)xP'
    if not src or not src.exists():
        return False, f'Variant source not found'
    shutil.copytree(src, dst, dirs_exist_ok=True)

    boards_dst = core / 'boards.txt'
    if boards_src and boards_src.exists() and boards_dst.exists():
        entry = boards_src.read_text()
        existing = boards_dst.read_text()
        if 'GENERIC_L412RBTXP' not in existing:
            with open(boards_dst, 'a') as f:
                f.write('\n' + entry)

    firmware_state['l412_installed'] = True
    _save_state()
    return True, 'L412 variant installed'


def read_ino(fw_path: Path):
    for name in ('rs41-vck.ino', 'rs41-nfw_sonde-firmware.ino'):
        p = fw_path / name
        if p.exists():
            return p.read_text(encoding='utf-8')
    return None


def read_config_source(fw_path: Path):


    cfg_h = fw_path / 'CONFIG.h'
    if cfg_h.exists():
        return cfg_h.read_text(encoding='utf-8')
    return read_ino(fw_path)


def parse_config(ino: str) -> dict:
    cfg = {}

    if re.search(r'^#define RSM4x4\b', ino, re.MULTILINE):
        cfg['_platform'] = 'RSM4x4'
    elif re.search(r'^#define RSM4x2\b', ino, re.MULTILINE):
        cfg['_platform'] = 'RSM4x2'
    else:
        cfg['_platform'] = 'none'

    m = re.search(r'#define NFW_VERSION\s+"([^"]*)"', ino)
    if m:
        cfg['_nfw_version'] = m.group(1)

    for m in re.finditer(r'^#define\s+(CALLSIGN)\s+"([^"]*)"', ino, re.MULTILINE):
        cfg[m.group(1)] = m.group(2)

    for m in re.finditer(r'^(?:constexpr\s+)?bool\s+(\w+)\s*=\s*(true|false)\s*;', ino, re.MULTILINE):
        cfg[m.group(1)] = (m.group(2) == 'true')

    for m in re.finditer(
        r'^(?:constexpr\s+)?(?:uint8_t|uint16_t|uint32_t|int8_t|int16_t|float|double)\s+(\w+)\s*=\s*(-?[\d.]+(?:e[+-]?\d+)?)\s*;',
        ino, re.MULTILINE
    ):
        val = m.group(2)
        try:
            cfg[m.group(1)] = float(val) if ('.' in val or 'e' in val.lower()) else int(val)
        except Exception:
            pass

    for m in re.finditer(r'^unsigned long\s+(\w+)\s*=\s*(\d+)\s*;', ino, re.MULTILINE):
        try:
            cfg[m.group(1)] = int(m.group(2))
        except Exception:
            pass

    for m in re.finditer(r'^(?:constexpr\s+)?unsigned int\s+(\w+)\s*=\s*(\d+)\s*;', ino, re.MULTILINE):
        try:
            cfg[m.group(1)] = int(m.group(2))
        except Exception:
            pass

    for m in re.finditer(r'^(?:constexpr\s+)?char\s+(\w+)\s*=\s*(-?\d+)\s*;', ino, re.MULTILINE):
        try:
            cfg[m.group(1)] = int(m.group(2))
        except Exception:
            pass

    for m in re.finditer(r'^float\s+(\w+)\s*=\s*(-?[\d.]+)\s*;', ino, re.MULTILINE):
        try:
            cfg[m.group(1)] = float(m.group(2))
        except Exception:
            pass

    for m in re.finditer(r'^uint8_t\s+(\w+)\s*=\s*(\d+)\s*;', ino, re.MULTILINE):
        try:
            cfg[m.group(1)] = int(m.group(2))
        except Exception:
            pass

    for m in re.finditer(r"^(?:constexpr\s+)?char\s+(\w+)\s*=\s*'(.)'\s*;", ino, re.MULTILINE):
        cfg[m.group(1)] = m.group(2)

    for m in re.finditer(r'^(?:constexpr\s+)?char\s+(\w+)\[\]\s*=\s*"([^"]*)"', ino, re.MULTILINE):
        cfg[m.group(1)] = m.group(2)

    for m in re.finditer(r'^String\s+(\w+)\s*=\s*"([^"]*)"', ino, re.MULTILINE):
        cfg[m.group(1)] = m.group(2)

    for m in re.finditer(
        r'^(?:constexpr\s+)?float\s+(\w+FreqTable)\[\]\s*=\s*\{([^}]+)\}', ino, re.MULTILINE
    ):
        vals = []
        for v in m.group(2).split(','):
            v = v.strip()
            if not v:
                continue
            try:
                vals.append(float(v))
            except Exception:
                pass
        cfg[m.group(1)] = vals if vals else [437.6]

    return cfg


_EXP_TYPE = (r'(?:unsigned\s+long|unsigned\s+int|unsigned\s+char|long\s+long|'
             r'uint8_t|uint16_t|uint32_t|uint64_t|int8_t|int16_t|int32_t|int64_t|'
             r'int|long|float|double|bool|char|String|byte|word|size_t)')
_EXP_DECL = re.compile(
    r'^(?:(?:constexpr|const|static|volatile)\s+)*' + _EXP_TYPE +
    r'\s+(\w+)\s*(\[\s*\d*\s*\])?\s*=\s*(.*)$', re.DOTALL)
_EXP_DECL_START = re.compile(r'^(?:(?:constexpr|const|static|volatile)\s+)*' + _EXP_TYPE + r'\s+\w+')
_EXP_DEFINE = re.compile(r'^#define\s+(\w+)(?:\s+(.+))?$')
_EXP_SECTION = re.compile(r'SECTION\s+([0-9]+[a-z]?)\s*-\s*(.+)')
_EXP_NUMSFX = re.compile(r'\b(\d*\.?\d+(?:[eE][+-]?\d+)?)[fFlLuU]+\b')
_EXP_SKIP = {'NFW_VERSION', 'RSM4x4', 'RSM4x2', 'RSM4x1', 'NFW_CONFIG_H', 'FACTORY_CAL_ACTIVE'}


def _export_strip_comments(ino):
    section = '(general)'
    in_block = False
    for raw in ino.split('\n'):
        out = []
        i, n = 0, len(raw)
        while i < n:
            if in_block:
                end = raw.find('*/', i)
                seg = raw[i:] if end == -1 else raw[i:end]
                ms = _EXP_SECTION.search(seg)
                if ms:
                    section = 'SECTION ' + ms.group(1) + ' - ' + ms.group(2).strip().rstrip('*').strip()
                if end == -1:
                    break
                in_block = False
                i = end + 2
                continue
            two = raw[i:i + 2]
            if two == '//':
                break
            if two == '/*':
                in_block = True
                i += 2
                continue
            out.append(raw[i])
            i += 1
        yield section, ''.join(out)


def export_config_text(ino: str) -> str:



    platform = 'unknown'
    if re.search(r'^#define\s+RSM4x4\b', ino, re.M):
        platform = 'RSM4x4'
    elif re.search(r'^#define\s+RSM4x2\b', ino, re.M):
        platform = 'RSM4x2'
    mv = re.search(r'#define\s+NFW_VERSION\s+"([^"]*)"', ino)
    version = mv.group(1) if mv else '?'

    order, bysec, seen = [], {}, set()
    buf = {'text': '', 'sec': None}

    def flush():
        stmt = buf['text'].strip().rstrip(';').strip()
        buf['text'] = ''
        if not stmt or buf['sec'] is None:
            return
        name = value = None
        md = _EXP_DEFINE.match(stmt)
        if md:
            name, value = md.group(1), (md.group(2) or '').strip() or '(enabled)'
        else:
            mm = _EXP_DECL.match(stmt)
            if mm:
                name, value = mm.group(1), ' '.join(mm.group(3).split()).strip()
        if not name or name in _EXP_SKIP or name in seen:
            return
        seen.add(name)
        value = _EXP_NUMSFX.sub(r'\1', value)
        if buf['sec'] not in bysec:
            bysec[buf['sec']] = []
            order.append(buf['sec'])
        bysec[buf['sec']].append((name, value))

    for section, code in _export_strip_comments(ino):
        s = code.strip()
        if not s:
            continue
        if buf['text'] == '':
            if not (s.startswith('#define') or _EXP_DECL_START.match(s)):
                continue
            buf['sec'] = section
        buf['text'] += ' ' + s
        if buf['text'].lstrip().startswith('#define') and '{' not in buf['text']:
            flush()
        elif ';' in buf['text'] and buf['text'].count('{') == buf['text'].count('}'):
            flush()

    lines = [
        '# ============================================================',
        '#  RS41-VCK Firmware Configuration',
        '#  Platform : ' + platform,
        '#  Firmware : ' + version,
        '#  Exported : ' + datetime.now().isoformat(timespec='seconds'),
        '#  A plain-text record of every option compiled into this build.',
        '# ============================================================',
    ]
    total = 0
    for sec in order:
        items = bysec[sec]
        if not items:
            continue
        width = max(len(nm) for nm, _ in items)
        lines.append('')
        lines.append('[' + sec + ']')
        for nm, v in items:
            lines.append('  ' + nm.ljust(width) + ' = ' + v)
            total += 1
    lines.append('')
    lines.append('# ' + str(total) + ' variables.')
    return '\n'.join(lines) + '\n'


def _fmt_num(v):
    if isinstance(v, float):
        if v.is_integer() and abs(v) < 1e16:
            return str(int(v))
        return repr(v)
    return str(int(v))


def apply_config(ino: str, user_cfg: dict, platform: str) -> str:
    c = ino

    c = re.sub(r'^(// )?#define RSM4x4\b[^\n]*', '// #define RSM4x4 // New PCB versions (STM32L412RBT6)', c, flags=re.MULTILINE)
    c = re.sub(r'^(// )?#define RSM4x2\b[^\n]*', '// #define RSM4x2  // Old PCB versions (STM32F100C8T6B)', c, flags=re.MULTILINE)
    if platform == 'RSM4x4':
        c = re.sub(r'^// #define RSM4x4\b', '#define RSM4x4', c, flags=re.MULTILINE, count=1)
    elif platform == 'RSM4x2':
        c = re.sub(r'^// #define RSM4x2\b', '#define RSM4x2', c, flags=re.MULTILINE, count=1)

    for key, value in user_cfg.items():
        if key.startswith('_'):
            continue

        if key == 'CALLSIGN':
            c = re.sub(
                rf'^(#define\s+{re.escape(key)}\s+)"[^"]*"',
                rf'\g<1>"{value}"', c, flags=re.MULTILINE, count=1)
            continue

        if isinstance(value, bool):
            vs = 'true' if value else 'false'
            c = re.sub(
                rf'^((?:constexpr\s+)?bool\s+{re.escape(key)}\s*=\s*)(true|false)(\s*;)',
                rf'\g<1>{vs}\3', c, flags=re.MULTILINE, count=1)

        elif isinstance(value, (int, float)):
            vs = _fmt_num(value)
            c = re.sub(
                rf'^((?:constexpr\s+)?(?:uint8_t|uint16_t|uint32_t|int8_t|int16_t|float|double)\s+{re.escape(key)}\s*=\s*)-?[\d.]+(?:e[+-]?\d+)?(\s*;)',
                rf'\g<1>{vs}\2', c, flags=re.MULTILINE, count=1)
            c = re.sub(
                rf'^(unsigned long\s+{re.escape(key)}\s*=\s*)\d+(\s*;)',
                rf'\g<1>{vs}\2', c, flags=re.MULTILINE, count=1)
            c = re.sub(
                rf'^((?:constexpr\s+)?unsigned int\s+{re.escape(key)}\s*=\s*)\d+(\s*;)',
                rf'\g<1>{vs}\2', c, flags=re.MULTILINE, count=1)
            c = re.sub(
                rf'^((?:constexpr\s+)?char\s+{re.escape(key)}\s*=\s*)-?\d+(\s*;)',
                rf'\g<1>{vs}\2', c, flags=re.MULTILINE, count=1)
            c = re.sub(
                rf'^(float\s+{re.escape(key)}\s*=\s*)-?[\d.]+(\s*;)',
                rf'\g<1>{vs}\2', c, flags=re.MULTILINE, count=1)
            c = re.sub(
                rf'^(uint8_t\s+{re.escape(key)}\s*=\s*)\d+(\s*;)',
                rf'\g<1>{vs}\2', c, flags=re.MULTILINE, count=1)
            if 'FreqTable' in key:
                c = re.sub(
                    rf'^((?:constexpr\s+)?float\s+{re.escape(key)}\[\]\s*=\s*\{{)[^}}]+(\}})',
                    rf'\g<1>{vs}\2', c, flags=re.MULTILINE, count=1)

        elif isinstance(value, list):
            if key == 'factoryMatrixU' and value:
                vs = ', '.join(_fmt_num(x) for x in value)
                c = re.sub(
                    rf'^((?:const\s+)?float\s+{re.escape(key)}\[\d*\]\s*=\s*\{{)[^}}]*(\}})',
                    rf'\g<1>{vs}\2', c, flags=re.MULTILINE, count=1)
                continue
            if 'FreqTable' in key and value:
                vs = ', '.join(_fmt_num(x) for x in value)
                c = re.sub(
                    rf'^((?:constexpr\s+)?float\s+{re.escape(key)}\[\]\s*=\s*\{{)[^}}]*(\}})',
                    rf'\g<1>{vs}\2', c, flags=re.MULTILINE, count=1)

        elif isinstance(value, str):
            if key in ('aprsSymbolCode', 'aprsSymbolTable'):
                c = re.sub(
                    rf"^((?:constexpr\s+)?char\s+{re.escape(key)}\s*=\s*)'[^']'(\s*;)",
                    rf"\g<1>'{value}'\2", c, flags=re.MULTILINE, count=1)
            elif len(value) == 1 and value not in ("'", '\\'):
                c = re.sub(
                    rf"^((?:constexpr\s+)?char\s+{re.escape(key)}\s*=\s*)'[^']'(\s*;)",
                    rf"\g<1>'{value}'\2", c, flags=re.MULTILINE, count=1)
            c = re.sub(
                rf'^((?:constexpr\s+)?char\s+{re.escape(key)}\[\]\s*=\s*)"[^"]*"',
                rf'\g<1>"{value}"', c, flags=re.MULTILINE, count=1)
            c = re.sub(
                rf'^(String\s+{re.escape(key)}\s*=\s*)"[^"]*"',
                rf'\g<1>"{value}"', c, flags=re.MULTILINE, count=1)

    return c


_KEY_RE = re.compile(r'^[A-Za-z_]\w{0,63}$')

def sanitize_config(user_cfg) -> dict:




    clean = {}
    if not isinstance(user_cfg, dict):
        return clean
    for k, v in user_cfg.items():
        if not isinstance(k, str) or not _KEY_RE.match(k):
            continue

        freq_table_keys = ('aprsFreqTable', 'rttyFrequencyMhz', 'morseFrequencyMhz')
        is_freq_table = k in freq_table_keys

        if isinstance(v, bool):
            clean[k] = v
        elif isinstance(v, int):
            clean[k] = v
        elif isinstance(v, float):
            if v != v or v in (float('inf'), float('-inf')):
                continue
            clean[k] = v
        elif isinstance(v, str):
            if is_freq_table and v.strip():
                comma_count = v.count(',')
                if comma_count == 1:
                    parts = v.split(',')
                    part0 = parts[0].strip()
                    part1 = parts[1].strip()
                    if part0 and part1 and part1.replace('.', '').replace('-', '').isdigit() and len(part1) <= 3:
                        try:
                            f = float(part0 + '.' + part1)
                            if 24.0 <= f <= 1300.0:
                                clean[k] = [f]
                                continue
                        except ValueError:
                            pass
                
                vals = []
                for part in v.split(','):
                    part = part.strip()
                    if not part:
                        continue
                    try:
                        f = float(part)
                        if 24.0 <= f <= 1300.0:
                            vals.append(f)
                    except ValueError:
                        pass
                if vals:
                    clean[k] = vals
                else:
                    clean[k] = v
                continue
            if len(v) > 200 or '"' in v or '\\' in v or any(ord(ch) < 32 for ch in v):
                continue
            clean[k] = v
        elif isinstance(v, list):
            if k == 'factoryMatrixU':
                if len(v) == 42 and all(
                        isinstance(x, (int, float)) and not isinstance(x, bool)
                        and float(x) == float(x) and float(x) not in (float('inf'), float('-inf'))
                        for x in v):
                    clean[k] = [float(x) for x in v]
                continue
            if is_freq_table and v:
                vals = []
                for x in v[:16]:
                    if isinstance(x, bool):
                        continue
                    if isinstance(x, (int, float)) and not (float(x) != float(x) or
                                        float(x) in (float('inf'), float('-inf'))):
                        if 24.0 <= float(x) <= 1300.0:
                            vals.append(float(x))
                if vals:
                    clean[k] = vals
                else:
                    clean[k] = v
                continue
            nums = []
            for x in v[:16]:
                if isinstance(x, bool):
                    continue
                if isinstance(x, (int, float)) and 24.0 <= float(x) <= 1100.0:
                    nums.append(float(x))
            if nums:
                clean[k] = nums

    def _plain_num(x):
        return type(x) in (int, float) and x == x and x not in (float('inf'), float('-inf'))
    if 'ledMode' in clean and not (type(clean['ledMode']) is int and 0 <= clean['ledMode'] <= 2):
        clean.pop('ledMode')
    if 'internalTempOffsetC' in clean:
        o = clean['internalTempOffsetC']
        if _plain_num(o) and -30 <= o <= 30:
            clean['internalTempOffsetC'] = round(float(o), 1)
        else:
            clean.pop('internalTempOffsetC')
    return clean


def extract_version(ino: str) -> str:
    m = re.search(r'NFW_VERSION[^\n]*?\bv(\.?\d\w*)', ino) or re.search(r'Version\s+v?(\.?\d\w*)', ino or '')
    return f'v{m.group(1)}' if m else 'v0'


def _save_subframe(serial: str, sub_bytes: bytes, result: dict):


    try:
        SUBFRAMES_DIR.mkdir(parents=True, exist_ok=True)
        stamp = datetime.now().strftime('%Y-%m-%d_%H-%M-%S')
        base  = SUBFRAMES_DIR / f'{serial}_{stamp}'
        base.with_suffix('.bin').write_bytes(sub_bytes)
        base.with_suffix('.json').write_text(json.dumps(result, indent=2), encoding='utf-8')
    except Exception:
        logging.exception('could not archive subframe for %s', serial)


def _stage_sketch(fw_path: Path, platform: str, patched_ino: str, user_cfg: dict):




    plat_dir    = SKETCH_DIR / platform
    sketch_root = plat_dir / 'rs41-vck'
    marker      = plat_dir / '.staged_from'

    ino_file = fw_path / 'rs41-vck.ino'
    if not ino_file.exists():
        ino_file = fw_path / 'rs41-nfw_sonde-firmware.ino'
    sig = f'{fw_path}|{ino_file.stat().st_mtime_ns}'
    fresh = (not marker.exists()) or marker.read_text() != sig or not sketch_root.exists()

    if fresh:
        if sketch_root.exists():
            shutil.rmtree(sketch_root)
        shutil.copytree(fw_path, sketch_root)
        plat_dir.mkdir(parents=True, exist_ok=True)
        marker.write_text(sig)
        bp = BUILD_DIR / platform
        if bp.exists():
            shutil.rmtree(bp)

    out_ino = sketch_root / 'rs41-vck.ino'
    if not out_ino.exists():
        out_ino = sketch_root / 'rs41-nfw_sonde-firmware.ino'
    out_ino.write_text(patched_ino, encoding='utf-8')
    config_h = sketch_root / 'CONFIG.h'
    if config_h.exists():
        patched_cfg = apply_config(config_h.read_text(encoding='utf-8'), user_cfg, platform)
        config_h.write_text(patched_cfg, encoding='utf-8')

    return sketch_root, fresh


def do_compile(job):
    job_id   = job['id']
    platform = job['platform']
    fw_path  = Path(job['fw_path'])
    user_cfg = job['config']

    def log(msg):
        job['logs'].append(msg)
        print(msg, flush=True)

    ts = lambda: datetime.now().strftime('%H:%M:%S')
    out_tmp = TMP_DIR / job_id

    try:
        job['status'] = 'running'
        log(f'[{ts()}] Compiling for {platform}...')

        ino = read_ino(fw_path)
        if not ino:
            raise RuntimeError('Cannot read .ino file')
        patched = apply_config(ino, user_cfg, platform)

        sketch_root, fresh = _stage_sketch(fw_path, platform, patched, user_cfg)
        if fresh:
            log(f'[{ts()}] Fresh source, this first build has to rebuild the core (slower).')
        else:
            log(f'[{ts()}] Reusing the build cache, only your config gets recompiled.')

        build_path = BUILD_DIR / platform
        build_path.mkdir(parents=True, exist_ok=True)
        out_tmp.mkdir(parents=True, exist_ok=True)

        cmd = [
            'arduino-cli', 'compile',
            '--fqbn', FQBN[platform],
            '--build-path', str(build_path),
            '--output-dir', str(out_tmp),
            str(sketch_root),
        ]
        log(f'[{ts()}] {" ".join(cmd)}')

        proc = subprocess.run(cmd, capture_output=True, text=True, timeout=600)
        for line in (proc.stdout + proc.stderr).splitlines():
            log(line)
        if proc.returncode != 0:
            raise RuntimeError(f'arduino-cli exited {proc.returncode}')

        bins = list(out_tmp.glob('*.bin'))
        if not bins:
            raise RuntimeError('No .bin in output directory')

        version = extract_version(ino)
        now = datetime.now()
        stamp_file = now.strftime('%y-%m-%d_%H-%M-%S')
        stamp_dir  = now.strftime('%Y-%m-%d_%H-%M-%S')
        serial     = job.get('serial') or ''
        serial_tag = f'_{serial}' if serial else ''
        out_name   = f'{stamp_file}_rs41-vck_{version}_{platform}{serial_tag}.bin'

        log_dir = LOGS_DIR / stamp_dir
        log_dir.mkdir(parents=True, exist_ok=True)
        final_bin = log_dir / out_name
        shutil.copyfile(bins[0], final_bin)

        cfg_src = sketch_root / 'CONFIG.h'
        if cfg_src.exists():
            shutil.copyfile(cfg_src, log_dir / 'CONFIG.h')
        else:
            src_ino_log = sketch_root / 'rs41-vck.ino'
            if not src_ino_log.exists():
                src_ino_log = sketch_root / 'rs41-nfw_sonde-firmware.ino'
            shutil.copyfile(src_ino_log, log_dir / 'config.ino')

        try:
            built_cfg = parse_config((cfg_src if cfg_src.exists() else sketch_root / 'rs41-nfw_sonde-firmware.ino')
                                     .read_text(encoding='utf-8'))
            log('')
            log('=== RS41-VCK identifiers (this build) ===')
            log(f"Serial            : {serial or '(none)'}")
            log(f"APRS callsign     : {built_cfg.get('aprsCall', '(default)')}")
            log(f"RTTY/Morse call   : {built_cfg.get('CALLSIGN', '(default)')}")
            _fac = platform == 'RSM4x2' or built_cfg.get('sensorCalibrationMode') == 2
            log(f"Calibration       : {'factory (Vaisala)' if _fac else 'NFW'}")
        except Exception:
            logging.exception('could not summarise build identifiers')

        job.update(status='done', bin_path=str(final_bin), bin_name=out_name,
                   log_dir=str(log_dir))
        log(f'[{ts()}] Done, built {out_name}')
        (log_dir / 'compile.log').write_text('\n'.join(job['logs']), encoding='utf-8')

    except Exception as e:
        job.update(status='error', error=str(e))
        log(f'[{ts()}] ERROR: {e}')
        try:
            fail_dir = LOGS_DIR / (datetime.now().strftime('%Y-%m-%d_%H-%M-%S') + '_FAILED')
            fail_dir.mkdir(parents=True, exist_ok=True)
            (fail_dir / 'compile.log').write_text('\n'.join(job['logs']), encoding='utf-8')
        except Exception:
            pass

    finally:
        shutil.rmtree(out_tmp, ignore_errors=True)
        with queue_lock:
            if job_id in queue_order:
                queue_order.remove(job_id)


def compile_worker():
    while True:
        job = compile_queue.get()
        try:
            do_compile(job)
        except Exception as e:
            print('Worker error:', e, flush=True)
        finally:
            compile_queue.task_done()


@app.route('/')
def serve_index():
    if ANALYTICS_HEAD:
        try:
            html = (Path(app.static_folder) / 'index.html').read_text(encoding='utf-8')
            html = html.replace('</head>', ANALYTICS_HEAD + '\n</head>', 1)
            return app.response_class(html, mimetype='text/html')
        except Exception:
            pass
    return send_from_directory('static', 'index.html')


@app.route('/api/challenge')
def api_challenge():
    _purge_tokens()
    a, b = _new_addition()
    token = secrets.token_hex(16)
    with _challenge_lock:
        _challenges[token] = {'a': a + b, 'e': time.time() + CHALLENGE_TTL}
    return jsonify(ok=True, token=token, a=a, b=b, question=f'{a} + {b}')


@app.route('/api/verify', methods=['POST'])
def api_verify():
    body  = request.get_json(silent=True) or {}
    token = body.get('token', '')
    raw   = str(body.get('answer', '') or '').strip()
    with _challenge_lock:
        rec = _challenges.pop(token, None)
    if not re.fullmatch(r'[0-9]{1,4}', raw) or not rec or rec['e'] < time.time() or rec['a'] != int(raw):
        return jsonify(ok=False, error='Incorrect answer. Try again.'), 400
    auth = secrets.token_hex(16)
    with _challenge_lock:
        _auth_tokens[auth] = time.time() + AUTH_TTL
    return jsonify(ok=True, auth=auth, expires_in=AUTH_TTL)


@app.route('/api/status')
def api_status():
    fw_path = firmware_state.get('path')
    version = None
    if fw_path:
        ino = read_ino(Path(fw_path))
        if ino:
            version = extract_version(ino)
    return jsonify(
        source=firmware_state.get('source'),
        version=version,
        l412_installed=firmware_state.get('l412_installed', False),
        ready=bool(fw_path and Path(fw_path).exists()),
        upload_enabled=ALLOW_ZIP_UPLOAD,
        bin_path=firmware_state.get('bin_path'),
    )


@app.route('/api/firmware/fetch', methods=['POST'])
def api_fetch():
    if not _is_verified():
        return jsonify(ok=False, error='Human verification required', need_verification=True), 401
    repo_dir = REPOS_DIR / 'rs41-nfw'
    try:
        if repo_dir.exists():
            r = subprocess.run(['git', 'pull'], cwd=repo_dir,
                               capture_output=True, text=True, timeout=120)
        else:
            r = subprocess.run(['git', 'clone', '--depth=1', GITHUB_REPO, str(repo_dir)],
                               capture_output=True, text=True, timeout=120)
        if r.returncode != 0:
            return jsonify(ok=False, error=(r.stderr or r.stdout).strip()), 500

        fw_path = repo_dir / 'rs41-nfw_sonde-firmware'
        if not fw_path.exists():
            return jsonify(ok=False, error='sonde-firmware folder not found'), 500

        firmware_state.update(source='github', path=str(fw_path))
        _save_state()

        ok, vmsg = install_l412_variant(repo_dir)
        if not ok:
            return jsonify(ok=False, error=f'Repo fetched but variant install failed: {vmsg}'), 500

        ino = read_ino(fw_path)
        version = extract_version(ino) if ino else 'unknown'
        return jsonify(ok=True, version=version, variant_msg=vmsg)

    except subprocess.TimeoutExpired:
        return jsonify(ok=False, error='Git timed out'), 500
    except Exception as e:
        return jsonify(ok=False, error=str(e)), 500


@app.route('/api/firmware/upload', methods=['POST'])
def api_upload():
    if not _is_verified():
        return jsonify(ok=False, error='Human verification required', need_verification=True), 401
    if not ALLOW_ZIP_UPLOAD:
        return jsonify(ok=False, error='ZIP upload is disabled on this server'), 403
    if 'file' not in request.files:
        return jsonify(ok=False, error='No file'), 400
    f = request.files['file']
    if not f.filename.endswith('.zip'):
        return jsonify(ok=False, error='Must be a .zip'), 400

    upload_dir = REPOS_DIR / 'upload'
    if upload_dir.exists():
        shutil.rmtree(upload_dir)
    upload_dir.mkdir(parents=True)

    zip_path = upload_dir / 'fw.zip'
    f.save(str(zip_path))
    try:
        with zipfile.ZipFile(zip_path) as zf:
            dest = upload_dir.resolve()
            total = 0
            for info in zf.infolist():
                target = (upload_dir / info.filename).resolve()
                if target != dest and dest not in target.parents:
                    return jsonify(ok=False, error='Unsafe path in zip'), 400
                total += info.file_size
                if total > 200 * 1024 * 1024:
                    return jsonify(ok=False, error='Zip contents too large'), 400
            zf.extractall(upload_dir)
    except zipfile.BadZipFile:
        return jsonify(ok=False, error='Not a valid .zip file (it may be corrupted or incomplete)'), 400
    except Exception as e:
        return jsonify(ok=False, error='Could not extract the zip: ' + str(e)), 400

    inos = list(upload_dir.rglob('rs41-nfw_sonde-firmware.ino'))
    if not inos:
        return jsonify(ok=False, error='rs41-nfw_sonde-firmware.ino was not found inside the zip. '
                                       'Zip the rs41-nfw_sonde-firmware folder (or the whole repo), not just CONFIG.h.'), 400

    fw_path = inos[0].parent
    firmware_state.update(source='upload', path=str(fw_path))
    _save_state()
    ino = read_ino(fw_path)
    version = extract_version(ino) if ino else 'unknown'
    return jsonify(ok=True, version=version)


@app.route('/api/bin/import', methods=['POST'])
def api_import_bin():




    if not _is_verified():
        return jsonify(ok=False, error='Human verification required', need_verification=True), 401

    if 'file' not in request.files:
        return jsonify(ok=False, error='No file'), 400

    f = request.files['file']
    raw_name = os.path.basename((f.filename or '').replace('\\', '/'))
    if not raw_name.lower().endswith('.bin'):
        return jsonify(ok=False, error='Must be a .bin file'), 400

    import_time = datetime.now().strftime('%Y%m%d_%H%M%S')
    safe_name = raw_name.replace(' ', '_')
    safe_name = re.sub(r'[^A-Za-z0-9_.\-]', '', safe_name) or 'firmware.bin'
    if not safe_name.lower().endswith('.bin'):
        safe_name += '.bin'
    bin_name = f'import_{import_time}_{safe_name}'
    bin_path = TMP_DIR / bin_name

    try:
        TMP_DIR.mkdir(parents=True, exist_ok=True)
        f.save(str(bin_path))
        if not bin_path.exists() or bin_path.stat().st_size == 0:
            if bin_path.exists():
                bin_path.unlink()
            return jsonify(ok=False, error='The .bin file is empty.'), 400

        firmware_state['bin_path'] = str(bin_path)
        firmware_state['source'] = 'imported_bin'
        _save_state()

        return jsonify(ok=True, bin_name=bin_name, original_name=safe_name,
                       bin_path=str(bin_path), bin_url=f'/api/bin/download/{bin_name}',
                       message='BIN imported successfully')
    except Exception as e:
        logging.exception('Error importing BIN file')
        try:
            if bin_path.exists():
                bin_path.unlink()
        except Exception:
            pass
        return jsonify(ok=False, error=f'Could not import BIN: {str(e)}'), 500


_IMPORT_BIN_RE = re.compile(r'^import_[0-9]{8}_[0-9]{6}_[A-Za-z0-9_.\-]+$')


@app.route('/api/bin/download/<name>')
def api_bin_download(name):
    if not _IMPORT_BIN_RE.match(name):
        return jsonify(ok=False, error='Not found'), 404
    path = TMP_DIR / name
    if not path.is_file():
        return jsonify(ok=False, error='File missing'), 404
    display_name = re.sub(r'^import_[0-9]{8}_[0-9]{6}_', '', name) or name
    return send_file(str(path), as_attachment=True, download_name=display_name,
                     mimetype='application/octet-stream')


@app.route('/api/config')
def api_config():
    fw_path = firmware_state.get('path')
    if not fw_path:
        return jsonify(ok=False, error='No firmware loaded'), 400
    src = read_config_source(Path(fw_path))
    if not src:
        return jsonify(ok=False, error='Cannot read firmware config'), 500
    return jsonify(ok=True, config=parse_config(src))


_SERIAL_RE = re.compile(r'^[A-Za-z][A-Za-z0-9]{3,11}$')

@app.route('/api/sonde_cal/<serial>')
def api_sonde_cal(serial):

    if not _is_verified():
        return jsonify(ok=False, error='Human verification required', need_verification=True), 401

    serial = (serial or '').strip().upper()
    if not _SERIAL_RE.match(serial):
        return jsonify(ok=False, error='Invalid serial number format.'), 400

    try:
        from rs41_subframe import (download_subframe_data, RS41Subframe,
                                    extract_firmware_cal, validate_cal)
    except Exception as e:
        logging.exception('rs41_subframe import failed')
        return jsonify(ok=False, error='Calibration module unavailable on the server.'), 500

    cache = SONDES_DIR / serial / 'cal.json'

    try:
        sub_bytes, telem = download_subframe_data(serial)
    except requests.exceptions.RequestException as e:
        if cache.exists():
            cached = json.loads(cache.read_text(encoding='utf-8'))
            cached['cached'] = True
            return jsonify(ok=True, **cached)
        return jsonify(ok=False, error=f'Could not reach SondeHub: {e}'), 502
    except Exception:
        logging.exception('subframe download failed')
        return jsonify(ok=False, error='Unexpected error contacting SondeHub.'), 502

    if not sub_bytes:
        if cache.exists():
            cached = json.loads(cache.read_text(encoding='utf-8'))
            cached['cached'] = True
            return jsonify(ok=True, **cached)
        return jsonify(ok=False, error=f'No calibration subframe found for serial {serial}.'), 404

    try:
        sub = RS41Subframe(raw_bytes=sub_bytes)
    except Exception as e:
        return jsonify(ok=False, error=f'Subframe could not be parsed: {e}'), 422

    ok, msg = validate_cal(sub.data)
    if not ok:
        return jsonify(ok=False, error=f'Calibration looks invalid: {msg}'), 422

    fw_cal = extract_firmware_cal(sub.data)

    telem = telem or {}
    snapshot = {k: telem.get(k) for k in
                ('temp', 'humidity', 'datetime', 'subtype', 'rs41_mainboard') if telem.get(k) is not None}

    result = {
        'serial': sub.data.get('serial') or serial,
        'cal': fw_cal,
        'mainboard': sub.data.get('mainboard_version'),
        'variant': sub.data.get('variant'),
        'telemetry': snapshot,
        'fetched': datetime.now().isoformat(timespec='seconds'),
    }

    try:
        (SONDES_DIR / serial).mkdir(parents=True, exist_ok=True)
        cache.write_text(json.dumps(result, indent=2), encoding='utf-8')
    except Exception:
        logging.exception('could not write sonde cal cache')

    _save_subframe(serial, sub_bytes, result)

    return jsonify(ok=True, cached=False, **result)


@app.route('/api/compile', methods=['POST'])
def api_compile():
    if not _is_verified():
        return jsonify(ok=False, error='Human verification required', need_verification=True), 401
    fw_path = firmware_state.get('path')
    if not fw_path or not Path(fw_path).exists():
        return jsonify(ok=False, error='No firmware loaded'), 400

    body = request.get_json() or {}
    platform = body.get('platform', 'RSM4x4')
    if platform not in FQBN:
        return jsonify(ok=False, error=f'Unknown platform: {platform}'), 400

    _cfg = sanitize_config(body.get('config', {}))
    _factory = (_cfg.get('sensorCalibrationMode') == 2
                or (platform == 'RSM4x2' and _cfg.get('sensorBoomEnable')))
    if _factory and len(_cfg.get('factoryMatrixU') or []) != 42:
        return jsonify(ok=False, error='Factory calibration is incomplete: download the sonde '
                                       'calibration (serial number) before building.'), 400

    serial = re.sub(r'[^A-Za-z0-9]', '', str(body.get('serial', '') or ''))[:12].upper()

    job_id = str(uuid.uuid4())[:8]
    job = {
        'id': job_id, 'status': 'queued', 'platform': platform,
        'fw_path': fw_path, 'config': sanitize_config(body.get('config', {})),
        'serial': serial,
        'logs': [], 'bin_path': None, 'bin_name': None, 'error': None,
        'log_dir': None, 'created': datetime.now().isoformat(),
    }

    with queue_lock:
        if len(queue_order) >= MAX_QUEUE:
            return jsonify(ok=False, error='Build queue is full, please try again shortly'), 429
        jobs[job_id] = job
        queue_order.append(job_id)
        position = len(queue_order) - 1
    compile_queue.put(job)

    return jsonify(ok=True, job_id=job_id, queue_position=position)


def _queue_counts():
    with queue_lock:
        order = list(queue_order)
    running = sum(1 for j in order if jobs.get(j, {}).get('status') == 'running')
    waiting = sum(1 for j in order if jobs.get(j, {}).get('status') == 'queued')
    return order, running, waiting


@app.route('/api/queue')
def api_queue():
    order, running, waiting = _queue_counts()
    return jsonify(ok=True, running=running, waiting=waiting, total=len(order))


@app.route('/api/job/<job_id>')
def api_job(job_id):
    job = jobs.get(job_id)
    if not job:
        return jsonify(ok=False, error='Not found'), 404
    order, _, waiting = _queue_counts()
    out = {k: v for k, v in job.items() if k not in ('config', 'fw_path')}
    out['queue_position'] = order.index(job_id) if job_id in order else -1
    out['queue_waiting']  = waiting
    return jsonify(ok=True, **out)


@app.route('/api/job/<job_id>/download')
def api_download(job_id):
    job = jobs.get(job_id)
    if not job or job['status'] != 'done':
        return jsonify(ok=False, error='Not ready'), 400
    p = Path(job['bin_path'])
    if not p.exists():
        return jsonify(ok=False, error='File missing'), 500
    return send_file(str(p), as_attachment=True, download_name=job['bin_name'],
                     mimetype='application/octet-stream')


@app.route('/api/job/<job_id>/config')
def api_job_config(job_id):
    job = jobs.get(job_id)
    if not job or not job.get('log_dir'):
        return jsonify(ok=False, error='Config not available'), 404
    log_dir = Path(job['log_dir'])
    src = log_dir / 'CONFIG.h'
    if not src.exists():
        src = log_dir / 'config.ino'
    if not src.exists():
        return jsonify(ok=False, error='Config not available'), 404
    text = export_config_text(src.read_text(encoding='utf-8'))
    buf = BytesIO(text.encode('utf-8'))
    buf.seek(0)
    return send_file(buf, as_attachment=True, download_name='rs41-vck-config.txt',
                     mimetype='text/plain')


@app.route('/api/job/<job_id>/rate', methods=['POST'])
def api_job_rate(job_id):
    job = jobs.get(job_id)
    if not job or not job.get('log_dir'):
        return jsonify(ok=False, error='Build not found'), 404
    body = request.get_json(silent=True) or {}
    try:
        rating = int(body.get('rating'))
    except (TypeError, ValueError):
        return jsonify(ok=False, error='Rating must be a number 1-5'), 400
    if not (1 <= rating <= 5):
        return jsonify(ok=False, error='Rating must be between 1 and 5'), 400
    log_file = Path(job['log_dir']) / 'compile.log'
    line = f"\n[{datetime.now().strftime('%Y-%m-%d %H:%M:%S')}] User firmware rating: {rating}/5\n"
    try:
        with open(log_file, 'a', encoding='utf-8') as f:
            f.write(line)
    except OSError as e:
        return jsonify(ok=False, error=f'Could not save rating: {e}'), 500
    return jsonify(ok=True, rating=rating)


def _bootstrap():
    for d in (REPOS_DIR, SKETCH_DIR, BUILD_DIR, TMP_DIR, LOGS_DIR, SUBFRAMES_DIR):
        d.mkdir(parents=True, exist_ok=True)
    _load_state()

    if not firmware_state.get('path') or not Path(firmware_state['path']).exists():
        candidates = [
            os.environ.get('FIRMWARE_DIR'),
            Path(__file__).resolve().parent / 'rs41-vck',
            Path(__file__).resolve().parent.parent / 'rs41-vck',
            Path('/app/rs41-vck'),
            Path('/workspace/rs41-vck'),
            Path(__file__).resolve().parent / 'rs41-nfw_sonde-firmware',
            Path(__file__).resolve().parent.parent / 'rs41-nfw_sonde-firmware',
        ]
        for c in candidates:
            if not c:
                continue
            cand = Path(c)
            if cand.exists() and ((cand / 'rs41-vck.ino').exists() or (cand / 'rs41-nfw_sonde-firmware.ino').exists()):
                firmware_state.update(source='local', path=str(cand.resolve()))
                _save_state()
                break

    if firmware_state.get('path') and not firmware_state.get('l412_installed', False):
        try:
            fw_p = Path(firmware_state['path'])
            ok, vmsg = install_l412_variant(fw_p)
            if not ok:
                install_l412_variant(Path(__file__).resolve().parent)
        except Exception as e:
            logging.warning(f'Could not auto-install L412 variant on startup: {e}')

    if TMP_DIR.exists():
        for child in TMP_DIR.iterdir():
            if child.is_dir():
                shutil.rmtree(child, ignore_errors=True)
            else:
                try: child.unlink()
                except OSError: pass
    threading.Thread(target=compile_worker, daemon=True).start()


_bootstrap()

if __name__ == '__main__':
    port = int(os.environ.get('PORT', 5000))
    try:
        from waitress import serve
        serve(app, host='0.0.0.0', port=port, threads=8)
    except ImportError:
        app.run(host='0.0.0.0', port=port, threaded=True)
