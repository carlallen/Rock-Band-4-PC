// The page: it asks the launcher (web/server.cpp) for the game's state each second, and leaves it commands. Its texts
// are in texts.js, in the launcher's language.
"use strict";

const $ = id => document.getElementById(id);
const { t, counted } = Texts;
const named = (group, ...words) => Object.fromEntries(words.map(word => [word, t(`${group}.${word}`)]));
const INSTRUMENTS = named("part", "guitar", "bass", "drums", "vocals");
const LEVELS = named("level", "easy", "medium", "hard", "expert");
const PARTS = Object.values(INSTRUMENTS), PARTS_SHORT = Object.values(named("short", "guitar", "bass", "drums", "vocals"));
const PAGES = ["partie", "chansons", "file", "profils"];
const NAME_MOST = 15;  // letters in a name, as the launcher's profiles
const LEVEL_MOST = 6;  // of a song, for each instrument, from 0
const VOTE_SONGS = 4, VOTE_MOST = 6;  // in a vote at first, and with those proposed
const ROWS = 100;  // songs shown at first, and at each "Show more"

// ---------------------------------------------------------------------------------------------------------------------
// Small tools

function el(tag, attributes = {}, ...children) {
  const element = document.createElement(tag);
  for (const [name, value] of Object.entries(attributes)) {
    if (value === undefined || value === null || value === false) continue;
    if (name.startsWith("on")) element.addEventListener(name.slice(2), value);
    else element.setAttribute(name === "class" ? "class" : name, value === true ? "" : value);
  }
  element.append(...children.filter(child => child !== null && child !== undefined));
  return element;
}

const kept = {
  read(name, otherwise) {
    try { return JSON.parse(localStorage.getItem("rb4." + name)) ?? otherwise; } catch { return otherwise; }
  },
  write(name, value) {
    try { localStorage.setItem("rb4." + name, JSON.stringify(value)); } catch { /* private browsing: not kept */ }
  },
};

const clock = ms => {
  const s = Math.max(0, Math.round(ms / 1000));
  return `${Math.floor(s / 60)}:${String(s % 60).padStart(2, "0")}`;
};
const words = ms => {
  const s = Math.max(0, Math.round(ms / 1000)), m = Math.floor(s / 60);
  return m ? `${m} min ${s % 60} s` : `${s} s`;
};
// A time played: "45 min", "3 h 05".
const hours = ms => {
  const m = Math.floor(ms / 60000);
  return m >= 60 ? `${Math.floor(m / 60)} h ${String(m % 60).padStart(2, "0")}` : m ? `${m} min` : `${Math.floor(ms / 1000)} s`;
};
// Why it was not done, in the words of the launcher or the game; else `otherwise`, a text's key.
const why = (word, otherwise) => t(word && Texts.has("why." + word) ? "why." + word : otherwise);

let toastTimer = 0;
function toast(text, bad = false, ms = bad ? 6000 : 3000) {
  const box = $("toast");
  box.textContent = text;
  box.className = bad ? "shown bad" : "shown";
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => { box.className = ""; }, ms);
}

// Asks the launcher. { ok, why, ... }: never throws.
async function api(method, path, body) {
  try {
    const answer = await fetch("/api/" + path, {
      method, cache: "no-store",
      headers: method === "GET" ? {} : { "Content-Type": "application/json", "X-RB4": "1" },
      body: body === undefined ? undefined : JSON.stringify(body),
    });
    if (answer.status === 401) {
      location.reload();  // the key changed: the page that says to scan the code
      return { ok: false, why: "" };
    }
    const data = await answer.json();
    return { ok: answer.ok, ...data };
  } catch {
    return { ok: false, why: "offline" };
  }
}

// { goes: the option it belongs to, value, hint }
function textField({ name, legend, text }) {
  const field = el("input", { type: "text", "data-text": name, maxlength: NAME_MOST, value: text.value, placeholder: text.hint, "aria-label": text.hint || legend, autocomplete: "off", spellcheck: "false" });
  field.addEventListener("input", () => {
    const own = $("ask-choices").querySelector(`input[name="${name}"][value="${text.goes}"]`);
    if (own) own.checked = true;
  });
  return field;
}

// A question before what the players see. Gives null when refused, else what was chosen by name.
function ask({ title, text = "", yes, choices = [] }) {
  const box = $("ask");
  $("ask-title").textContent = title;
  $("ask-text").textContent = text;
  $("ask-yes").textContent = yes;
  $("ask-choices").replaceChildren(...choices.map(choice =>
    el("fieldset", {}, el("legend", {}, choice.legend), ...(choice.options || []).map(option =>
      el("label", {},
        el("input", { type: "radio", name: choice.name, value: option.value, checked: option.value === choice.value }),
        el("span", { class: "chip" }, option.label))), choice.text ? textField(choice) : null)));
  return new Promise(resolve => {
    box.returnValue = "";
    box.addEventListener("close", () => {
      if (box.returnValue !== "yes") return resolve(null);
      const chosen = {};
      for (const choice of choices) {
        const typed = box.querySelector(`input[data-text="${choice.name}"]`)?.value.trim();
        const picked = box.querySelector(`input[name="${choice.name}"]:checked`)?.value;
        chosen[choice.name] = !choice.options ? typed : choice.text && picked === choice.text.goes ? picked + typed : picked;
      }
      resolve(chosen);
    }, { once: true });
    box.showModal();
    (choices.some(choice => !choice.options) ? box.querySelector("input[data-text]") : $("ask-yes")).focus();
  });
}
$("ask-no").addEventListener("click", () => $("ask").close("no"));

// ---------------------------------------------------------------------------------------------------------------------
// The state, each second

let state = null;      // the launcher's last answer
let stateAt = 0;       // performance.now() then
let busy = false;      // a command is on its way
const lastInstrument = {};  // a place left free keeps the name of what was played there

async function refresh() {
  const answer = await api("GET", "state");
  if (answer.ok) {
    // The launcher's language changed: the page again, in the new one.
    if (answer.language !== Texts.language && !$("ask").open) return location.reload();
    state = answer;
    stateAt = performance.now();
    for (const place of state.places) if (place.playing && INSTRUMENTS[place.instrument]) lastInstrument[place.place] = place.instrument;
    if (state.library !== songsRevision) readSongs();
    if (state.profiles !== profilesRevision) readProfiles();
  } else if (answer.why) {
    state = null;
  }
  show();
}

let refreshing = null;
function refreshSoon() {  // one at a time
  refreshing ??= refresh().finally(() => { refreshing = null; });
  return refreshing;
}
setInterval(() => { if (!document.hidden) refreshSoon(); }, 1000);
document.addEventListener("visibilitychange", () => { if (!document.hidden) refreshSoon(); });

async function command(body, done) {
  if (busy) return;
  busy = true;
  show();
  const answer = await api("POST", "command", body);
  busy = false;
  if (answer.ok) { if (done) toast(done); } else toast(why(answer.why, "failed.command"), true);
  await refreshSoon();
}

// ---------------------------------------------------------------------------------------------------------------------
// The song being played

const position = () => {
  const song = state.song;
  const passed = song.paused || song.over ? 0 : performance.now() - stateAt;
  return song.length ? Math.min(song.position + passed, song.length) : song.position + passed;
};

function showTime() {
  if (!state || !state.song) return;
  const song = state.song, players = state.places.filter(place => place.playing);
  const levels = [...new Set(players.map(place => LEVELS[place.level]).filter(Boolean))];
  const parts = [levels.join(" / "), players.length ? counted("players", players.length) : ""];
  if (song.over) parts.push(t("now.over.line"));
  else if (song.length) parts.push(t("now.left", { time: words(song.length - position()) }));
  $("now-line").textContent = parts.filter(Boolean).join(" · ");
  $("now-progress").hidden = !song.length;
  if (song.length) $("now-progress").firstElementChild.style.width = `${Math.min(100, 100 * position() / song.length)}%`;
}
setInterval(showTime, 250);

// Who plays there. A place is the game's (1 and 4 guitar or bass, 2 drums, 3 vocals); a player, the launcher's.
const nameOf = place => place.name || (place.player ? t("player.n", { n: place.player }) : INSTRUMENTS[place.instrument] || t("player"));

function slot(place, can) {
  if (!place.playing) {
    const was = INSTRUMENTS[lastInstrument[place.place]];
    if (!place.can_join && !was) return null;
    return el("div", { class: "slot free" },
      el("span", {}, t("slot.free", { parts: was || place.fits.map(each => INSTRUMENTS[each]).filter(Boolean).join(t("or")) })),
      place.can_join ? el("button", { type: "button", class: "link", disabled: !can, onclick: () => add(place) }, t("add.player"))
                     : el("span", { class: "small" }, t("slot.nobody")));
  }
  const alone = state.places.filter(each => each.playing).length < 2;
  return el("div", { class: "slot" },
    el("div", { class: "who" }, avatarOf(profileNamed(place.profile)),
      el("div", {}, el("b", {}, `${nameOf(place)} · ${INSTRUMENTS[place.instrument] || t("slot.unknown")}`),
        place.player ? el("button", { type: "button", class: "link small", onclick: () => who(place) }, t(place.profile ? "who.change" : "who.choose")) : null)),
    el("p", {}, place.track ? t("slot.level", { level: LEVELS[place.level] || t("slot.level.unknown") }) : t("slot.choosing")),
    el("div", { class: "actions" },
      place.track ? el("button", { type: "button", class: "chip", disabled: !can, onclick: () => difficulty(place) }, t("difficulty") + " ▾") : null,
      el("button", { type: "button", class: "chip", disabled: !can || alone, title: alone ? t("why.last-player") : null, onclick: () => remove(place) }, t("remove"))));
}

async function who(place) {
  const answer = await api("GET", "players"), row = answer.ok ? answer.players.find(each => each.player === place.player) : null;
  if (!row) return toast(why(answer.why, "failed.players"), true);
  const typed = row.text && row.value.startsWith(row.text) ? row.value.slice(row.text.length) : "";
  const chosen = await ask({
    title: t("who.title", { n: place.player }), yes: t("choose"),
    text: t(place.in_game ? "who.in-game" : "who.not-in-game") + (place.player === 1 ? " " + t("who.first") : ""),
    choices: [{ name: "who", legend: t("profile"), value: typed ? row.text : row.value,
      options: [...row.values.map(each => ({ value: each.value, label: each.value ? each.label : t("who.nobody") })), ...row.text ? [{ value: row.text, label: t("who.name-only") }] : []],
      text: row.text ? { goes: row.text, value: typed, hint: t("name") } : null }],
  });
  if (!chosen || chosen.who === undefined || chosen.who === row.value) return;
  if (chosen.who === row.text) return toast(t("why.bad-name"), true);
  const done = await api("PUT", "players", { player: place.player, who: chosen.who });
  if (done.ok) toast(t("who.done", { n: place.player })); else toast(why(done.why, "failed.who"), true);
  await refreshSoon();
}

const pauses = () => state.song.paused ? "" : " " + t("pauses");

async function difficulty(place) {
  const chosen = await ask({
    title: t("difficulty.title", { name: nameOf(place) }), yes: t("change"),
    text: t("difficulty.text") + pauses(),
    choices: [{ name: "level", legend: t("difficulty.new"), value: place.level, options: Object.entries(LEVELS).map(([value, label]) => ({ value, label })) }],
  });
  if (!chosen || !chosen.level || chosen.level === place.level) return;
  command({ action: "difficulty", place: place.place, level: chosen.level }, t("difficulty.done", { name: nameOf(place), level: LEVELS[chosen.level] }));
}

async function remove(place) {
  const yes = await ask({
    title: t("remove.title", { name: nameOf(place) }), yes: t("remove"),
    text: t("remove.text", { part: INSTRUMENTS[place.instrument] || nameOf(place) }) + pauses(),
  });
  if (yes) command({ action: "remove", place: place.place }, t("remove.done", { name: nameOf(place) }));
}

async function add(place) {
  const fits = place.fits.filter(each => INSTRUMENTS[each]);
  const chosen = await ask({
    title: t("add.player"), yes: t("add"), text: t("add.text"),
    choices: [
      { name: "instrument", legend: t("instrument"), value: fits.includes(lastInstrument[place.place]) ? lastInstrument[place.place] : fits[0], options: fits.map(value => ({ value, label: INSTRUMENTS[value] })) },
      { name: "level", legend: t("difficulty"), value: "medium", options: Object.entries(LEVELS).map(([value, label]) => ({ value, label })) },
    ],
  });
  if (chosen) command({ action: "add", place: place.place, ...chosen }, t("add.done"));
}

$("pause").addEventListener("click", () => {
  if (state?.song) command({ action: state.song.paused ? "resume" : "pause" });
});
$("skip").addEventListener("click", async () => {
  const next = state.queue.songs[0];
  const yes = await ask({
    title: t("skip.title"), yes: t("skip"),
    text: next ? t("skip.next", { title: next.title }) : t("skip.none"),
  });
  if (yes) command({ action: "skip" }, t("skip.done"));
});

let slotsShown = "";
function showGame() {
  const song = state?.song, can = !!song && !state.online && !song.over && !busy;
  $("now-kicker").textContent = t(!song ? "now.none" : song.over ? "now.over" : song.paused ? "now.paused" : "now.playing");
  $("now-title").textContent = song ? song.title :
    !state ? t("status.unreachable") : Texts.has("now." + state.game) ? t("now." + state.game) : "";
  $("now-artist").textContent = song ? song.artist : "";
  $("now-progress").hidden = !song;
  $("now-line").textContent = song ? "" :
    !state ? t("now.unreachable.line") : Texts.has(`now.${state.game}.line`) ? t(`now.${state.game}.line`) : "";
  const notice = $("now-notice");
  notice.hidden = !song || !(state.online || song.menu_open);
  notice.textContent = t(state?.online ? "now.online" : "now.menu");
  $("now-buttons").hidden = !song;
  if (song) {
    $("pause").textContent = t(song.paused ? "resume" : "pause");
    $("pause").disabled = !can;
    $("skip").disabled = !can || !song.quickplay || !state.queue.songs.length;
    $("skip").title = song.quickplay ? (state.queue.songs.length ? "" : t("why.last-song")) : t("why.not-quickplay");
  }
  // Built again only when it changes, for a button not to go from under a finger.
  const places = song ? state.places : [];
  const shown = JSON.stringify([places, can, lastInstrument, song?.paused, profilesRevision]);
  if (shown !== slotsShown) {
    slotsShown = shown;
    $("slots").replaceChildren(...places.map(place => slot(place, can)).filter(Boolean));
  }
  showTime();
}

function showStatus() {
  const box = $("status");
  const [key, kind] = !state ? ["unreachable", "bad"] :
    { off: ["off", ""], silent: ["silent", "bad"], menus: ["menus", "on"], song: [state.song?.paused ? "paused" : "song", "on"] }[state.game] || ["off", ""];
  const text = t("status." + key);
  if (box.textContent !== text) box.textContent = text;
  box.className = "status " + kind;
}

function show() {
  showStatus();
  showGame();
  showQueue();
  showVote();
}

// ---------------------------------------------------------------------------------------------------------------------
// The queue

let queueShown = "", dragging = null;

async function changeQueue(songs, done) {
  const answer = await api("PUT", "queue", { revision: state.queue.revision, songs });
  if (answer.ok) { if (done) toast(done); } else toast(why(answer.why, "failed.queue"), true);
  await refreshSoon();
}

async function addToQueue(song, next) {
  const answer = await api("POST", "queue", { song: song.name, where: next ? "next" : "last" });
  if (answer.ok) toast(t(next ? "queue.first" : "queue.added", { title: song.title }));
  else toast(why(answer.why, "failed.add"), true);
  await refreshSoon();
}

function queueNames() { return state.queue.songs.map(song => song.name); }

function move(from, to) {
  const names = queueNames();
  if (to < 0 || to >= names.length || to === from) return;
  names.splice(to, 0, ...names.splice(from, 1));
  changeQueue(names);
}

function drag(event, list, from) {
  const item = event.currentTarget.closest("li"), items = [...list.querySelectorAll("li[data-at]")];
  dragging = { to: from };
  item.classList.add("dragged");
  event.currentTarget.setPointerCapture(event.pointerId);
  const follow = moved => {
    let to = items.length - 1;
    for (let i = 0; i < items.length; ++i) {
      const box = items[i].getBoundingClientRect();
      if (moved.clientY < box.top + box.height / 2) { to = i > from ? i - 1 : i; break; }
    }
    dragging.to = to;
    items.forEach((each, i) => {
      each.classList.toggle("before", i === to && to < from);
      each.classList.toggle("after", i === to && to > from);
    });
  };
  const end = over => {
    grip.removeEventListener("pointermove", follow);
    grip.removeEventListener("pointerup", end);
    grip.removeEventListener("pointercancel", end);
    const { to } = dragging;
    dragging = null;
    queueShown = "";
    if (over.type === "pointerup" && to !== from) move(from, to); else showQueue();
  };
  const grip = event.currentTarget;
  grip.addEventListener("pointermove", follow);
  grip.addEventListener("pointerup", end);
  grip.addEventListener("pointercancel", end);
  event.preventDefault();
}

function queueItem(list, song, at, count) {
  return el("li", { "data-at": at },
    el("span", { class: "rank" }, `${at + 1}.`),
    el("span", { class: "name" }, song.title, song.artist ? el("span", { class: "muted" }, " · " + song.artist) : null),
    song.length ? el("span", { class: "muted small move" }, clock(song.length)) : null,
    el("button", { type: "button", class: "small-button move", disabled: at === 0, "aria-label": t("queue.up", { title: song.title }), onclick: () => move(at, at - 1) }, "↑"),
    el("button", { type: "button", class: "small-button move", disabled: at === count - 1, "aria-label": t("queue.down", { title: song.title }), onclick: () => move(at, at + 1) }, "↓"),
    el("button", { type: "button", class: "small-button", "aria-label": t("queue.remove", { title: song.title }), onclick: () => changeQueue(queueNames().filter((_, i) => i !== at)) }, "✕"),
    el("span", { class: "grip", "aria-hidden": "true", title: t("queue.drag"), onpointerdown: event => drag(event, list, at) }, "⠿"));
}

function showQueue() {
  if (dragging) return;
  const queue = state?.queue, shown = JSON.stringify([queue?.songs, queue?.coming, queue?.live, !!state]);
  if (shown === queueShown) return;
  queueShown = shown;
  const songs = queue?.songs || [], coming = queue?.coming || [];
  for (const note of document.querySelectorAll("[data-queue-note]")) {
    note.textContent = !queue ? "" : t(queue.live ? "queue.note.live" : "queue.note.waiting");
  }
  for (const list of document.querySelectorAll("[data-queue]")) {
    list.replaceChildren(
      ...coming.map(song => el("li", { class: "coming" }, el("span", { class: "name" }, t("queue.coming", { title: song.title })))),
      ...songs.map((song, at) => queueItem(list, song, at, songs.length)));
    if (!songs.length && !coming.length) list.append(el("li", { class: "empty" }, t("queue.empty")));
  }
  const total = songs.reduce((sum, song) => sum + song.length, 0);
  $("queue-count").textContent = songs.length ? `${counted("songs.n", songs.length)}${total ? " · " + words(total) : ""}` : "";
  $("clear").hidden = !songs.length;
}

$("clear").addEventListener("click", async () => {
  const count = state?.queue.songs.length;
  if (count && await ask({ title: t("queue.clear.title"), yes: t("queue.clear.yes"), text: counted("queue.clear.text", count) })) changeQueue([], t("queue.cleared"));
});

// ---------------------------------------------------------------------------------------------------------------------
// The vote: a few songs, one vote for each device; the winner goes first in the queue

let voteShown = "", votedSongs = "", voteKnown = null, voteTold = null;  // what is drawn; the last vote and the last result this page knows

function voteResult(result) {
  if (result.why === "cancelled") return toast(t("vote.cancelled"));
  if (!result.song) return toast(t("vote.nobody"), false, 6000);
  const won = counted("vote.won", result.votes, { title: result.song.title }) + (result.drawn ? t("vote.drawn") : "");
  if (result.why) toast(`${t("vote.won.not-queued", { won })} ${why(result.why, "failed.queue")}`, true);
  else toast(t("vote.won.first", { won }), false, 6000);
}

function showVote() {
  const vote = state?.vote || null, result = state?.vote_result || null;
  if (state) {
    if (voteTold !== null && result && result.id !== voteTold) voteResult(result);
    else if (voteKnown !== null && vote && vote.id !== voteKnown) toast(t("vote.opened"));
    if (result || voteTold === null) voteTold = result ? result.id : 0;
    if (vote || voteKnown === null) voteKnown = vote ? vote.id : 0;
  }
  const alone = !!state && state.devices < 2;
  for (const button of document.querySelectorAll("[data-vote-start]")) button.disabled = !state || !!vote || alone || state.online;
  for (const note of document.querySelectorAll("[data-vote-note]")) {
    note.hidden = !alone || !!vote;
    note.textContent = t("vote.alone");
  }
  const shown = JSON.stringify(vote && [vote.id, vote.songs, vote.mine]);
  if (shown === voteShown) return;
  voteShown = shown;
  $("vote").hidden = !vote;
  if (vote) {
    const most = Math.max(1, vote.voters);
    $("vote-songs").replaceChildren(...vote.songs.map(song => {
      const mine = song.name === vote.mine;
      const button = el("button", { type: "button", class: "vote-song", "aria-pressed": String(mine), onclick: () => onVote({ action: "choose", song: mine ? "" : song.name }) },
        el("span", { class: "name" }, song.title, song.artist ? el("span", { class: "muted" }, " · " + song.artist) : null),
        el("b", {}, counted("vote.for-song", song.votes)));
      button.style.setProperty("--part", `${100 * song.votes / most}%`);
      return button;
    }));
    $("vote-propose").hidden = vote.songs.length >= VOTE_MOST;
  }
  showVoteTime();
  // The songs' "+ Vote".
  const names = JSON.stringify(vote && vote.songs.map(song => song.name));
  if (names !== votedSongs && songs.length) showSongs();
  votedSongs = names;
}

function showVoteTime() {
  const vote = state?.vote;
  if (!vote) return;
  const left = vote.left - (performance.now() - stateAt);
  $("vote-line").textContent = `${left > 0 ? clock(Math.ceil(left / 1000) * 1000) : t("vote.over")} · ${counted("vote.votes", vote.voters)} · ${counted("vote.devices", state.devices)}`;
}
setInterval(showVoteTime, 250);

async function onVote(body, done) {
  const answer = await api("POST", "vote", { id: state?.vote?.id, ...body });
  if (!answer.ok) toast(why(answer.why, "failed.vote"), true); else if (done) toast(done);
  await refreshSoon();
}

async function startVote() {
  const queued = [...new Set(queueNames())].slice(0, VOTE_SONGS);
  const listed = found.how === "closest" ? [] : found.songs, some = Math.min(VOTE_SONGS, listed.length);
  const from = [];
  if (queued.length > 1) from.push({ value: "queue", label: t("vote.from.queue", { n: queued.length }) });
  if (some > 1) from.push({ value: "random", label: t(listed.length < songs.length ? "vote.from.search" : "vote.from.random", { n: some, all: listed.length }) });
  if (!from.length) return toast(t("why.too-few"), true);
  const chosen = await ask({
    title: t("vote.start"), yes: t("vote.start.yes"),
    text: t("vote.start.text"),
    choices: [{ name: "from", legend: t("vote.songs"), value: from[0].value, options: from },
      { name: "seconds", legend: t("vote.length"), value: "60", options: [{ value: "30", label: "30 s" }, { value: "60", label: "1 min" }, { value: "120", label: "2 min" }] }],
  });
  if (!chosen) return;
  let names = queued;
  if (chosen.from === "random") {
    const left = listed.map(song => song.name);
    names = Array.from({ length: some }, () => left.splice(Math.floor(Math.random() * left.length), 1)[0]);
  }
  onVote({ action: "start", songs: names, seconds: Number(chosen.seconds) });
}
for (const button of document.querySelectorAll("[data-vote-start]")) button.addEventListener("click", startVote);

$("vote-end").addEventListener("click", async () => {
  const id = state?.vote?.id;
  const chosen = await ask({
    title: t("vote.end.title"), yes: t("vote.end.yes"),
    choices: [{ name: "how", legend: t("vote.end.how"), value: "count", options: [{ value: "count", label: t("vote.end.count") }, { value: "cancel", label: t("vote.end.cancel") }] }],
  });
  if (chosen) onVote({ action: "end", id, count: chosen.how === "count" });
});

// ---------------------------------------------------------------------------------------------------------------------
// The songs

let songs = [], songsRevision = null, readingSongs = false;
let part = "", onlyFavourites = false, sort = { by: "", down: false }, limit = ROWS, selected = 0;
let found = { songs: [], words: [], how: "all" };
let limits = PARTS.map(() => [null, null]);  // the least and the most difficulty, for each instrument
const favourites = new Set(kept.read("favourites", []));

async function readSongs() {
  if (readingSongs) return;
  readingSongs = true;
  const answer = await api("GET", "songs");
  readingSongs = false;
  if (!answer.ok) return;
  songsRevision = answer.revision;
  songs = answer.songs.map(([name, title, artist, album, year, genre, length, levels, source, pack]) =>
    Search.prepare({ name, title, artist, album, year, genre, length, levels, source, pack }, [album, genre, source, pack, year || ""]));
  search();
}

const isLimited = ([least, most]) => least !== null || most !== null;
// The instruments the list is about: the one chosen, else those with a limit.
const partsAsked = () => part !== "" ? [Number(part)] : PARTS.map((_, at) => at).filter(at => isLimited(limits[at]));
const levelOf = song => {
  const asked = partsAsked();
  return Math.max(...(asked.length ? asked.map(at => song.levels[at]) : song.levels));
};
const KEYS = {
  title: song => song.search.title, artist: song => song.search.artist, genre: song => Search.norm(song.genre), source: song => Search.norm(song.source),
  year: song => song.year, length: song => song.length, level: levelOf,
};

function search() {
  const among = songs.filter(song => (part === "" || song.levels[Number(part)] >= 0) &&
    Search.within(song.levels, limits) && (!onlyFavourites || favourites.has(song.name)));
  found = Search.find(among, $("q").value);
  if (sort.by) {
    const key = KEYS[sort.by], way = sort.down ? -1 : 1;
    found.songs = found.songs.map((song, at) => [key(song), at, song])
      .sort((a, b) => (typeof a[0] === "string" ? a[0].localeCompare(b[0], Texts.language) : a[0] - b[0]) * way || a[1] - b[1]).map(each => each[2]);
  }
  selected = 0;
  limit = ROWS;
  amongFilters = among.length;
  showSongs();
}

const marked = text => Search.pieces(text, found.how === "exact" ? found.words : []).map(([piece, on]) => on ? el("mark", { class: "hl" }, piece) : piece);

function levelsOf(song) {
  return song.levels.map((level, at) => part !== "" && Number(part) !== at ? null :
    el("span", { class: level < 0 ? "level none" : "level", title: t(level < 0 ? "song.level.none" : "song.level", { part: PARTS[at], level }) },
      `${PARTS_SHORT[at]} `, el("b", {}, level < 0 ? "–" : String(level))));
}

const canPropose = song => !!state?.vote && state.vote.songs.length < VOTE_MOST && !state.vote.songs.some(each => each.name === song.name);

function songRow(song, at) {
  const star = el("button", { type: "button", class: "star", "aria-pressed": String(favourites.has(song.name)), "aria-label": t("favourite.one", { title: song.title }) }, favourites.has(song.name) ? "★" : "☆");
  star.addEventListener("click", () => {
    if (!favourites.delete(song.name)) favourites.add(song.name);
    kept.write("favourites", [...favourites]);
    const on = favourites.has(song.name);
    star.setAttribute("aria-pressed", String(on));
    star.textContent = on ? "★" : "☆";
  });
  const details = [song.artist, song.length ? clock(song.length) : "", ...partsAsked().map(at => `${PARTS[at]} ${song.levels[at]}/${LEVEL_MOST}`)].filter(Boolean).join(" · ");
  return el("tr", { class: at === selected ? "sel" : null },
    el("td", {}, ...marked(song.title), el("span", { class: "sub" }, details)),
    el("td", { class: "artist" }, ...marked(song.artist)),
    el("td", { class: "year wide-only" }, song.year ? String(song.year) : ""),
    el("td", { class: "wide-only" }, ...marked(song.genre)),
    el("td", { class: "length mid-only" }, song.length ? clock(song.length) : ""),
    el("td", { class: "mid-only" }, el("div", { class: "levels" }, ...levelsOf(song))),
    el("td", { class: "wide-only" }, ...marked(song.pack ? `${song.source} · ${song.pack}` : song.source)),
    el("td", { class: "doing" }, star, " ",
      el("button", { type: "button", class: "add", title: t("song.add.title"), onclick: event => { addToQueue(song, event.shiftKey); remember(); } }, t("song.add")),
      canPropose(song) ? el("button", { type: "button", class: "add vote-it", title: t("song.vote.title"), onclick: () => onVote({ action: "propose", song: song.name }, t("vote.proposed", { title: song.title })) }, t("song.vote")) : null));
}

let amongFilters = 0;  // how many songs the filters leave, before the words
function showSongs() {
  const asked = $("q").value.trim(), none = !found.songs.length;
  $("count").textContent = songs.length ? t("songs.count", { shown: found.how === "closest" ? 0 : found.songs.length, all: songs.length }) : "";
  const notice = $("songs-notice");
  notice.hidden = false;
  if (songsRevision === "" || songsRevision === null) notice.textContent = t("songs.reading");
  else if (!songs.length) notice.textContent = t("songs.none");
  else if (none && !asked && limits.some(isLimited)) notice.textContent = t("songs.none.filters");
  else if (none && !asked) notice.textContent = t(onlyFavourites ? "songs.none.favourites" : "songs.none.part");
  else if (none) notice.textContent = t(amongFilters ? "songs.none.words" : "songs.none.filters");
  else if (found.how === "closest") notice.textContent = t("songs.closest");
  else if (found.how === "near") notice.textContent = t("songs.near");
  else notice.hidden = true;
  document.querySelector(".songs").hidden = none;
  $("rows").replaceChildren(...found.songs.slice(0, limit).map(songRow));
  $("more").hidden = found.songs.length <= limit;
  $("more").textContent = t("songs.more", { n: found.songs.length - limit });
  for (const button of document.querySelectorAll("[data-sort]")) {
    const th = button.closest("th");
    if (button.dataset.sort === sort.by) th.setAttribute("aria-sort", sort.down ? "descending" : "ascending");
    else th.removeAttribute("aria-sort");
  }
  showRecent();
}

function select(at) {
  const rows = $("rows").children;
  if (!rows.length) return;
  rows[selected]?.classList.remove("sel");
  selected = Math.max(0, Math.min(at, rows.length - 1));
  rows[selected].classList.add("sel");
  rows[selected].scrollIntoView({ block: "nearest" });
}

let recent = kept.read("recent", []);
function remember() {
  const text = $("q").value.trim();
  if (Search.norm(text).length < 3 || found.how !== "exact") return;
  recent = [text, ...recent.filter(each => Search.norm(each) !== Search.norm(text))].slice(0, 6);
  kept.write("recent", recent);
}
function showRecent() {
  const box = $("recent");
  box.hidden = !!$("q").value || !recent.length;
  if (box.hidden) return;
  box.replaceChildren(el("span", { class: "small muted" }, t("recent")),
    ...recent.map(text => el("button", { type: "button", class: "chip", onclick: () => { $("q").value = text; search(); } }, text)),
    el("button", { type: "button", class: "link small", onclick: () => { recent = []; kept.write("recent", recent); showRecent(); } }, t("recent.clear")));
}

let typing = 0;
$("q").addEventListener("input", () => {
  clearTimeout(typing);
  typing = setTimeout(search, 150);
});
$("q").addEventListener("change", remember);
$("q").addEventListener("keydown", event => {
  if (event.key === "ArrowDown" || event.key === "ArrowUp") {
    event.preventDefault();
    select(selected + (event.key === "ArrowDown" ? 1 : -1));
  } else if (event.key === "Enter" && !event.isComposing) {
    event.preventDefault();
    clearTimeout(typing);
    // What was typed since the last search counts.
    if (Search.norm($("q").value) !== found.words.join(" ")) search();
    const song = found.songs[selected];
    if (song && $("q").value.trim()) { remember(); addToQueue(song, event.shiftKey); }
  }
});
document.addEventListener("keydown", event => {
  if ($("ask").open) return;
  const typed = event.target.closest?.("input, select, textarea");
  if ((event.key === "/" && !typed) || (event.ctrlKey && event.key.toLowerCase() === "f" && page === "chansons")) {
    event.preventDefault();
    if (page !== "chansons") location.hash = "chansons";
    go("chansons");
    $("q").focus();
    $("q").select();
  } else if (event.key === "Escape" && document.activeElement === $("q")) {
    event.preventDefault();
    $("q").value = "";
    search();
  }
});
$("parts").addEventListener("click", event => {
  const chip = event.target.closest("[data-part]");
  if (!chip) return;
  part = chip.dataset.part;
  for (const each of document.querySelectorAll("[data-part]")) each.classList.toggle("on", each === chip);
  search();
});
// The least and the most difficulty of each instrument.
function limitSaid([least, most]) {
  return least === most ? String(least) : t(least === null ? "limits.most" : most === null ? "limits.least" : "limits.both", { least, most });
}
function showLimits() {
  $("limits-said").textContent = limits.map((limit, at) => isLimited(limit) ? `${PARTS[at]} ${limitSaid(limit)}` : "").filter(Boolean).join(" · ");
  $("limits-clear").hidden = !limits.some(isLimited);
  $("limits-fold").classList.toggle("on", limits.some(isLimited));
  for (const select of $("limits-rows").querySelectorAll("select")) {
    const value = limits[Number(select.dataset.at)][Number(select.dataset.end)];
    select.value = value === null ? "" : String(value);
    select.classList.toggle("on", value !== null);
  }
}
$("limits-rows").append(...PARTS.map((name, at) => el("div", { class: "limits-row" }, el("span", {}, name),
  ...["min", "max"].map((word, end) => el("select", { "data-at": at, "data-end": end, "aria-label": t(end ? "limits.max" : "limits.min", { name }) },
    el("option", { value: "" }, `${word} –`),
    ...Array.from({ length: LEVEL_MOST + 1 }, (_, level) => el("option", { value: level }, `${word} ${level}`)))))));
$("limits-rows").addEventListener("change", event => {
  const { at, end } = event.target.dataset, limit = limits[Number(at)], value = event.target.value === "" ? null : Number(event.target.value);
  limit[Number(end)] = value;
  // The least stays under the most: the other one follows.
  if (limit[0] !== null && limit[1] !== null && limit[0] > limit[1]) limit[1 - Number(end)] = value;
  showLimits();
  search();
});
$("limits-clear").addEventListener("click", () => {
  limits = PARTS.map(() => [null, null]);
  showLimits();
  search();
});
const showFold = () => { $("limits-fold").textContent = t($("limits").open ? "limits.fold" : "limits.unfold"); };
$("limits").addEventListener("toggle", () => {
  showFold();
  kept.write("limits-open", $("limits").open);
});
$("limits").open = kept.read("limits-open", false);
showFold();
showLimits();
const showFavourites = () => { $("favourites").textContent = `${t("favourites")} ${onlyFavourites ? "★" : "☆"}`; };
showFavourites();
$("favourites").addEventListener("click", () => {
  onlyFavourites = !onlyFavourites;
  $("favourites").classList.toggle("on", onlyFavourites);
  $("favourites").setAttribute("aria-pressed", String(onlyFavourites));
  showFavourites();
  search();
});
for (const button of document.querySelectorAll("[data-sort]")) {
  button.addEventListener("click", () => {
    const by = button.dataset.sort;
    sort = sort.by !== by ? { by, down: false } : !sort.down ? { by, down: true } : { by: "", down: false };
    search();
  });
}
$("more").addEventListener("click", () => { limit += ROWS; showSongs(); });
$("read-again").addEventListener("click", async () => {
  const answer = await api("POST", "songs/read", {});
  toast(answer.ok ? t("songs.reading") : why(answer.why, "failed.read"), !answer.ok);
});

// ---------------------------------------------------------------------------------------------------------------------
// The profiles

let profiles = [], profilesRevision = null, looks = { avatars: [], colors: [] }, readingProfiles = false;
const openProfiles = new Set(), wholeProfiles = new Set();  // their songs shown; all of them
const SONGS_FIRST = 20;

const profileNamed = id => id ? profiles.find(profile => profile.id === id) : undefined;

function avatarOf(profile) {
  if (!profile) return null;
  const image = el("img", { class: "avatar", src: profile.avatar, alt: "" });
  image.style.borderColor = profile.color;
  image.addEventListener("error", () => { image.src = "/web/avatar-photo.svg"; }, { once: true });
  return image;
}

async function readProfiles() {
  if (readingProfiles) return;
  readingProfiles = true;
  const answer = await api("GET", "profiles");
  readingProfiles = false;
  $("profiles-notice").hidden = answer.ok;
  if (!answer.ok) {
    $("profiles-notice").textContent = why(answer.why, "failed.players");
    return;
  }
  profilesRevision = answer.revision;
  ({ profiles } = answer);
  looks = { avatars: answer.avatars, colors: answer.colors };
  showProfiles();
  if (state) showGame();
}

function profileCard(profile) {
  const parts = {};
  let time = 0;
  for (const song of profile.songs) {
    for (const [instrument, { count, ms }] of Object.entries(song.parts)) {
      const part = parts[instrument] ??= { songs: 0, ms: 0 };
      part.ms += ms;
      time += ms;
      if (count) ++part.songs;
    }
  }
  const played = profile.songs.filter(song => Object.values(song.parts).some(part => part.count));
  const roles = [profile.current ? t("profile.launcher") : "", profile.player ? t("player.n", { n: profile.player }) : ""].filter(Boolean).join(" · ");
  const known = Object.keys(INSTRUMENTS).filter(each => parts[each]).sort((a, b) => parts[b].ms - parts[a].ms);
  const shown = wholeProfiles.has(profile.id) ? played : played.slice(0, SONGS_FIRST);
  const details = el("details", { open: openProfiles.has(profile.id), ontoggle: event => { if (event.target.open) openProfiles.add(profile.id); else openProfiles.delete(profile.id); } },
    el("summary", {}, t("profile.songs")),
    el("ul", { class: "played" }, ...shown.map(song => el("li", {},
      el("span", {}, song.title, song.artist ? el("span", { class: "muted" }, " · " + song.artist) : null),
      el("span", { class: "small light" }, Object.entries(song.parts).filter(([, part]) => part.count)
        .map(([instrument, part]) => (INSTRUMENTS[instrument] || instrument) + (part.count > 1 ? ` × ${part.count}` : "")).join(", "))))),
    shown.length < played.length ? el("button", { type: "button", class: "link small", onclick: () => { wholeProfiles.add(profile.id); showProfiles(); } }, t("profile.all", { n: played.length })) : null);
  return el("article", { class: "panel profile" },
    el("div", { class: "who" }, avatarOf(profile), el("div", {}, el("h2", {}, profile.name), roles ? el("p", { class: "small muted" }, roles) : null)),
    el("dl", { class: "totals" },
      el("div", {}, el("dt", {}, t("profile.time")), el("dd", {}, hours(time))),
      el("div", {}, el("dt", {}, t("profile.songs")), el("dd", {}, String(played.length)))),
    known.length ? el("table", { class: "parts" }, el("tbody", {}, ...known.map(each => el("tr", {},
      el("th", { scope: "row" }, INSTRUMENTS[each]), el("td", {}, counted("songs.n", parts[each].songs)), el("td", {}, hours(parts[each].ms)))))) :
      el("p", { class: "muted small" }, t("profile.nothing")),
    played.length ? details : null);
}

function showProfiles() { $("profiles").replaceChildren(...profiles.map(profileCard)); }

$("new-profile").addEventListener("click", async () => {
  if (!looks.avatars.length) return toast(t("why.offline"), true);
  const picture = avatar => { const image = el("img", { class: "avatar", src: `/web/avatar-${avatar}.svg`, alt: Texts.has("avatar." + avatar) ? t("avatar." + avatar) : avatar }); return image; };
  const disc = (color, at) => { const spot = el("i", { class: "color", role: "img", "aria-label": Texts.has("color." + at) ? t("color." + at) : t("color.n", { n: at + 1 }) }); spot.style.background = color; return spot; };
  const chosen = await ask({
    title: t("profiles.new"), yes: t("profile.create"), text: t("profile.create.text"),
    choices: [
      { name: "name", legend: t("name"), text: { value: "" } },
      { name: "avatar", legend: t("avatar"), value: looks.avatars[0], options: looks.avatars.map(value => ({ value, label: picture(value) })) },
      { name: "color", legend: t("color"), value: "0", options: looks.colors.map((color, at) => ({ value: String(at), label: disc(color, at) })) },
    ],
  });
  if (!chosen) return;
  if (!chosen.name) return toast(t("why.bad-name"), true);
  const answer = await api("POST", "profiles", { name: chosen.name, avatar: chosen.avatar, color: Number(chosen.color) });
  if (answer.ok) toast(t("profile.created", { name: chosen.name })); else toast(why(answer.why, "failed.profile"), true);
  await refreshSoon();
});

// ---------------------------------------------------------------------------------------------------------------------
// The pages

let page = "";
function go(to) {
  if (to === page) return;
  page = to;
  document.body.dataset.page = page;
  for (const each of PAGES) $("page-" + each).hidden = each !== page;
  for (const link of document.querySelectorAll("nav a")) {
    if (link.dataset.page === page) link.setAttribute("aria-current", "page"); else link.removeAttribute("aria-current");
  }
  window.scrollTo(0, 0);
  if (page === "chansons" && matchMedia("(pointer: fine)").matches) $("q").focus();
}
const asked = () => { const to = location.hash.slice(1); return PAGES.includes(to) ? to : "partie"; };
window.addEventListener("hashchange", () => go(asked()));

// The key stays in the cookie, not in the address, which may be shown or shared.
if (location.search) history.replaceState(null, "", "/" + location.hash);
go(asked());
search();
refreshSoon();
