// Makes the player's folder ready to sign in to a server: what play.ps1 -NoStart does on Windows, for Linux. The folder's
// "user" has the settings and the account, copied from the normal game's the first time, which is only ever read.
import { cpSync, existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { GAME_FOLDER, readPlayer, writePlayer } from './player.mjs';

// Hosts the game is built to contact. The server answers for all of them, so it contacts no one else (as in play.ps1).
const GAME_HOSTS = ['rb-rivals-prod-p16.hmxservices.com', 'rb-rivals-dev.hmxservices.com',
  'rb-cdn-dev.hmxservices.com', 'rb4-activityfeed.s3.amazonaws.com'];

const readJson = (path) => JSON.parse(readFileSync(path, 'utf8').replace(/^\uFEFF/, ''));
// The password is in some of them: for this user only.
const writeJson = (path, value) => writeFileSync(path, JSON.stringify(value, null, 4), { mode: 0o600 });

// Throws, with what to tell the player, when the game is not there or has never run.
export function prepareFolder({ folder, server, onlineId, config, game = GAME_FOLDER }) {
  const player = readPlayer(folder);
  if (!player) {
    throw new Error(`There is no player in ${folder}.`);
  }
  if (!existsSync(join(game, 'game_code', 'eboot.bin'))) {
    throw new Error('Rock Band 4 is not installed here yet. Install it with Rock Band 4 Launcher first.');
  }
  if (!existsSync(join(game, 'RB4'))) {
    throw new Error('RB4 is missing next to the launcher. Unpack the release again.');
  }
  const user = join(folder, 'user');
  if (!existsSync(join(user, 'users.json'))) {
    const base = join(game, 'user');
    if (!['config.json', 'users.json'].every((name) => existsSync(join(base, name)))) {
      throw new Error('Start the normal game once from Rock Band 4 Launcher, close it, then turn this on again.');
    }
    mkdirSync(user, { recursive: true });
    for (const name of ['cache', 'input_config', 'keys.json', 'config.json', 'users.json']) { // the last says it is whole
      if (existsSync(join(base, name))) {
        cpSync(join(base, name), join(user, name), { recursive: true });
      }
    }
  }
  writePlayer(folder, { ...player, server });

  const settings = readJson(join(user, 'config.json'));
  settings.Network = {
    ...settings.Network,
    connected_to_network: true,
    shad_net_enabled: true,
    shadnet_server: `${server}:${config.identityPort}`,
    shadnet_webapi_server: `http://${server}:${config.webApiPort}`,
    enable_upnp: false,
  };
  writeJson(join(user, 'config.json'), settings);

  // The game signs in with what is in this file, so the password is in it as plain text.
  const users = readJson(join(user, 'users.json'));
  for (const entry of users.Users.user) {
    entry.shadnet_enabled = entry.player_index === 1;
    if (entry.shadnet_enabled) {
      Object.assign(entry, { user_name: onlineId, shadnet_npid: onlineId, shadnet_password: player.password });
    }
  }
  writeJson(join(user, 'users.json'), users);
  writeJson(join(user, 'host_overrides.json'),
    Object.fromEntries(GAME_HOSTS.map((name) => [name, `http://${server}:${config.apiPort}`])));
}
