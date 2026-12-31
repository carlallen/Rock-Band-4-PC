// The songs' search: accents, case and punctuation do not count; every word must be there; a slip of the fingers is
// forgiven when nothing matches exactly. Without the page, for its tests too.
"use strict";

const Search = (() => {
  const LETTERS = { "ø": "o", "ß": "ss", "æ": "ae", "œ": "oe", "đ": "d", "ł": "l", "ð": "d", "þ": "th", "&": " and " };

  // One character, plain: "É" is "e", an apostrophe nothing ("Don't" is "dont"), other signs a space ("AC/DC", "ac dc").
  function plain(character) {
    const lower = character.toLowerCase();
    if (LETTERS[lower]) return LETTERS[lower];
    if (/['’‘`´]/.test(lower)) return "";
    const base = lower.normalize("NFD").replace(/\p{M}/gu, "");
    return /^[\p{L}\p{N}]+$/u.test(base) ? base : " ";
  }

  function norm(text) {
    let out = "";
    for (const character of text) out += plain(character);
    return out.replace(/\s+/g, " ").trim();
  }

  // Once for each song, not at each key: { title, artist, more: [...] } is given its plain texts.
  function prepare(song, more) {
    const title = norm(song.title), artist = norm(song.artist);
    const all = [title, artist, ...more.map(text => norm(String(text || "")))].filter(Boolean).join(" ");
    song.search = {
      title, artist, all,
      joined: `${title.replaceAll(" ", "")} ${artist.replaceAll(" ", "")}`,  // "acdc" is "AC/DC"
      words: [...new Set(all.split(" "))],
    };
    return song;
  }

  const has = (search, word) => search.all.includes(word) || (word.length >= 4 && search.joined.includes(word));

  // How many letters to change to make b of a, up to `most` (else most + 1). Two letters swapped count for one.
  function distance(a, b, most) {
    if (Math.abs(a.length - b.length) > most) return most + 1;
    let before = null, last = Array.from({ length: b.length + 1 }, (_, i) => i);
    for (let i = 1; i <= a.length; ++i) {
      const now = [i];
      let least = i;
      for (let j = 1; j <= b.length; ++j) {
        let cost = Math.min(last[j] + 1, now[j - 1] + 1, last[j - 1] + (a[i - 1] === b[j - 1] ? 0 : 1));
        if (before && i > 1 && j > 1 && a[i - 1] === b[j - 2] && a[i - 2] === b[j - 1]) cost = Math.min(cost, before[j - 2] + 1);
        now.push(cost);
        least = Math.min(least, cost);
      }
      if (least > most) return most + 1;
      before = last;
      last = now;
    }
    return Math.min(last[b.length], most + 1);
  }

  const forgiven = word => word.length < 4 ? 0 : word.length < 8 ? 1 : 2;

  // Whether one of the song's words is nearly this one, or starts nearly so (it may not be typed to its end).
  function nearly(search, word, more = 0) {
    const most = forgiven(word) + (word.length >= 4 ? more : 0);
    if (has(search, word)) return 0;
    if (!most) return Infinity;
    let best = Infinity;
    for (const each of search.words) {
      const d = Math.min(distance(word, each, most), each.length > word.length ? distance(word, each.slice(0, word.length), most) : Infinity);
      if (d <= most && d < best) best = d;
    }
    return best;
  }

  // The best first: the title is it, starts with it, then the artist, then a word that starts so.
  function rank(search, query, words) {
    if (search.title === query) return 0;
    if (search.title.startsWith(query)) return 1;
    if (search.artist === query) return 2;
    if (search.artist.startsWith(query)) return 3;
    if (` ${search.title}`.includes(` ${query}`)) return 4;
    if (words.every(word => ` ${search.title} ${search.artist}`.includes(` ${word}`))) return 5;
    if (words.every(word => search.title.includes(word) || search.artist.includes(word))) return 6;
    return 7;
  }

  // { songs, words, how }: how is "all" (nothing asked), "exact", "near" (with a slip) or "closest" (not what was
  // asked: a few that look like it).
  function find(songs, text) {
    const query = norm(text), words = query.split(" ").filter(Boolean);
    if (!words.length) return { songs, words, how: "all" };
    const exact = songs.filter(song => words.every(word => has(song.search, word)));
    if (exact.length) {
      const ranked = exact.map((song, at) => [rank(song.search, query, words), at, song]);
      ranked.sort((a, b) => a[0] - b[0] || a[1] - b[1]);
      return { songs: ranked.map(each => each[2]), words, how: "exact" };
    }
    const near = [];
    songs.forEach((song, at) => {
      let sum = 0;
      for (const word of words) if ((sum += nearly(song.search, word)) === Infinity) return;
      near.push([sum, at, song]);
    });
    if (near.length) {
      near.sort((a, b) => a[0] - b[0] || a[1] - b[1]);
      return { songs: near.map(each => each[2]), words, how: "near" };
    }
    const closest = [];
    songs.forEach((song, at) => {
      let found = 0, sum = 0;
      for (const word of words) {
        const d = nearly(song.search, word, 1);
        if (d !== Infinity) { found += word.length; sum += d; }
      }
      if (found >= 3) closest.push([-found, sum, at, song]);
    });
    closest.sort((a, b) => a[0] - b[0] || a[1] - b[1] || a[2] - b[2]);
    return { songs: closest.slice(0, 5).map(each => each[3]), words, how: "closest" };
  }

  // Whether a song's levels, 0 to 6 for each instrument (-1: it has not that one), are within the limits, [least, most]
  // for each: null is no limit. A limit asks for the instrument.
  const within = (levels, limits) => limits.every(([least, most], at) =>
    (least === null && most === null) || (levels[at] >= (least ?? 0) && levels[at] <= (most ?? 6)));

  // The text in pieces: [[piece, whether a word asked is there], ...].
  function pieces(text, words) {
    const characters = [...text], from = [];
    let flat = "";
    characters.forEach((character, at) => {
      for (const c of plain(character)) { flat += c; from.push(at); }
    });
    const on = new Array(characters.length).fill(false);
    for (const word of words) {
      for (let at = flat.indexOf(word); word && at >= 0; at = flat.indexOf(word, at + 1)) {
        for (let i = from[at]; i <= from[at + word.length - 1]; ++i) on[i] = true;
      }
    }
    const out = [];
    characters.forEach((character, at) => {
      if (out.length && out[out.length - 1][1] === on[at]) out[out.length - 1][0] += character;
      else out.push([character, on[at]]);
    });
    return out;
  }

  return { norm, prepare, find, within, pieces, distance };
})();

if (typeof module !== "undefined") module.exports = Search;
