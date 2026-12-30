// Valve's steam_api64.dll (Linux: libsteam_api.so), which the two programs here load. It is not part of this project: whoever hosts
// gets it from Valve, who ask for their agreement first. It is taken from the SDK's zip, wherever people
// keep one, and only if Valve signed it. Linux libraries have no signature: there it is taken from the games that Steam
// itself installed, or from the SDK, and from nowhere else.
import { execFileSync, spawnSync } from 'node:child_process';
import { copyFileSync, existsSync, mkdtempSync, readFileSync, readdirSync, realpathSync, renameSync, rmSync, statSync } from 'node:fs';
import { homedir, tmpdir } from 'node:os';
import { join, parse } from 'node:path';
import { fileURLToPath } from 'node:url';

export const STEAM_FOLDER = fileURLToPath(new URL('build', import.meta.url));
const FROM_GAMES = fileURLToPath(new URL('../client/steamdll.ps1', import.meta.url));
const WINDOWS = process.platform === 'win32';
const NAME = WINDOWS ? 'steam_api64.dll' : 'libsteam_api.so';
const IN_ZIP = `sdk/redistributable_bin/${WINDOWS ? 'win64' : 'linux64'}/${NAME}`;
const NEEDED = ['SteamAPI_ISteamNetworkingSockets_ConnectP2P', 'SteamAPI_ManualDispatch_Init'];

// Short lines: the launcher's Online tab cuts long ones.
export const HOW_TO_GET_IT = !WINDOWS ? `Online play needs a file of Valve's, libsteam_api.so, and none of your Steam games has a new enough one.
Games that run through Proton do not have it: it comes with games made for Linux.
Either install a newer game with a Linux version in Steam (a free one will do), or take it from Valve:
  1. Open https://partner.steamgames.com/downloads/list and sign in with your Steam account.
  2. Read their agreement, and accept it if you agree.
  3. Download the newest Steamworks SDK, as a zip, into Downloads. Do not unpack it.
Then turn this off and on again.` : `None of your Steam games has a new enough steam_api64.dll, a file of Valve's that playing through Steam needs.
Install a newer game (a free one will do), or take it from Valve, who want you to agree to their terms first:
  1. Open https://partner.steamgames.com/downloads/list and sign in with your Steam account.
  2. Read their agreement, and accept it if you agree.
  3. Download the newest Steamworks SDK, as a zip.
Then start this again. It looks in Downloads, on the Desktop, in the main folder of this drive and in your
Rock Band 4 folder. If the zip is somewhere else, drag it onto online\\invite-friend-steam.cmd.`;

const GAME_FOLDER = fileURLToPath(new URL('../..', import.meta.url));
const PLACES = [...new Set([
  ...['Downloads', 'Desktop', 'OneDrive/Desktop', 'Documents'].map((name) => join(homedir(), name)),
  ...[GAME_FOLDER, homedir()].map((path) => parse(path).root).flatMap((root) => [root, join(root, 'Downloads')]),
  GAME_FOLDER,
])];

// 64-bit code with the functions for connecting two players.
export function isSteamDll(path) {
  const data = readFileSync(path);
  if (!WINDOWS) { // a 64-bit ELF file for x86-64
    return data.length > 0x40 && data.toString('latin1', 0, 4) === '\x7fELF' && data[4] === 2 && data.readUInt16LE(18) === 62
      && NEEDED.every((name) => data.includes(name));
  }
  return data.length > 0x100 && data.toString('latin1', 0, 2) === 'MZ' && data.readUInt16LE(data.readUInt32LE(0x3c) + 4) === 0x8664
    && NEEDED.every((name) => data.includes(name));
}

function signedByValve(path) {
  if (!WINDOWS) {
    return true; // nothing to check it by: see the top
  }
  const signature = execFileSync('powershell', ['-NoProfile', '-Command',
    '$s = Get-AuthenticodeSignature -LiteralPath $env:RB4_FILE; "$($s.Status) $($s.SignerCertificate.Subject)"'],
  { encoding: 'utf8', env: { ...process.env, RB4_FILE: path } });
  return /^Valid .*O=Valve Corp/.test(signature);
}

function sdksIn(place) {
  try {
    return readdirSync(place).filter((name) => /^steamworks_sdk.*\.zip$/i.test(name)).map((name) => join(place, name));
  } catch {
    return []; // not there, or not ours to read
  }
}

// The folders of games of the Steam installations of this user: Steam's own, and Flatpak's and Snap's.
function gameFolders(home = homedir()) {
  const folders = new Set();
  const add = (path) => {
    try {
      folders.add(realpathSync(join(path, 'steamapps', 'common')));
    } catch {
      // not there
    }
  };
  for (const place of ['.steam/steam', '.steam/root', '.local/share/Steam', '.var/app/com.valvesoftware.Steam/.local/share/Steam',
    'snap/steam/common/.local/share/Steam']) {
    const steam = join(home, place);
    add(steam);
    try {
      const list = readFileSync(join(steam, 'steamapps', 'libraryfolders.vdf'), 'utf8');
      [...list.matchAll(/"path"\s+"([^"]+)"/g)].forEach(([, path]) => add(path.replaceAll('\\\\', '\\')));
    } catch {
      // no other libraries
    }
  }
  return [...folders];
}

// Every file of that name in a folder, 7 folders deep at the most. Links are not followed.
function filesNamed(name, folder, depth = 7) {
  let entries;
  try {
    entries = readdirSync(folder, { withFileTypes: true });
  } catch {
    return [];
  }
  return entries.flatMap((entry) => {
    const path = join(folder, entry.name);
    return entry.isDirectory() ? (depth ? filesNamed(name, path, depth - 1) : []) : entry.isFile() && entry.name === name ? [path] : [];
  });
}

// The newest one of the Steam games on Linux (steamdll.ps1 on Windows).
export function takeFromGames(to, folders = gameFolders()) {
  console.log(`Looking for a file of Valve's (${NAME}) in your Steam games. This happens once.`);
  const files = folders.flatMap((folder) => filesNamed(NAME, folder)).map((path) => ({ path, stat: statSync(path) }))
    .filter(({ stat }) => stat.size <= 4 * 1024 * 1024).sort((a, b) => b.stat.mtimeMs - a.stat.mtimeMs);
  const found = files.find(({ path }) => {
    try {
      return isSteamDll(path);
    } catch {
      return false;
    }
  });
  if (found) {
    copyFileSync(found.path, `${to}.new`);
    renameSync(`${to}.new`, to); // whole when it is there
    console.log(`Using the one of ${found.path}`);
  }
}

// One file out of a zip: tar.exe is Windows' own; on Linux whichever of these there is.
function unpack(zip, name, to) {
  if (WINDOWS) {
    execFileSync(join(process.env.SystemRoot, 'System32', 'tar.exe'), ['-x', '-f', zip, '-C', to, name], { stdio: 'ignore' });
    return;
  }
  const tools = [['unzip', ['-q', '-o', zip, name, '-d', to]], ['bsdtar', ['-x', '-f', zip, '-C', to, name]],
    ['python3', ['-I', '-c', 'import sys, zipfile; zipfile.ZipFile(sys.argv[1]).extract(sys.argv[2], sys.argv[3])', zip, name, to]]];
  if (!tools.some(([tool, args]) => spawnSync(tool, args, { stdio: 'ignore' }).status === 0)) {
    throw new Error(`${zip} could not be read`);
  }
}

// Where it is, after taking it from this SDK or the newest one there is. Null when there is none.
export function findSteamDll({ sdk = null, folder = STEAM_FOLDER, places = PLACES, isGenuine = signedByValve } = {}) {
  const dll = join(folder, NAME);
  if (existsSync(dll)) {
    return dll;
  }
  const zips = sdk ? [sdk] : places.flatMap(sdksIn).sort((a, b) => statSync(b).mtimeMs - statSync(a).mtimeMs);
  for (const zip of zips) {
    const work = mkdtempSync(join(tmpdir(), 'rb4valve-'));
    try {
      unpack(zip, IN_ZIP, work);
      if (isSteamDll(join(work, IN_ZIP)) && isGenuine(join(work, IN_ZIP))) {
        console.log(`Using Valve's file from ${zip}`);
        copyFileSync(join(work, IN_ZIP), dll);
        return dll;
      }
    } catch {
      // Not a whole SDK. The next one may be.
    } finally {
      rmSync(work, { recursive: true });
    }
  }
  if (!sdk && places === PLACES && !WINDOWS) {
    takeFromGames(dll);
  } else if (!sdk && places === PLACES) { // no SDK: a Steam game's own
    spawnSync('powershell', ['-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', FROM_GAMES, '-To', dll], { stdio: 'inherit' });
  }
  return existsSync(dll) ? dll : null;
}
