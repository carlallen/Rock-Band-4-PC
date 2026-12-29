// Play a Show: the band plays several songs, and votes for each. The game knows shows only without a session, so this is
// one of our own, made of what it does in a session: the band goes to the library, where the games show the vote over it
// (the emulator's online_show.cpp), and the song that won is a setlist of one that nobody has to confirm. After it the
// band is in the library again, for the next vote, or in the green room when the show is over.
#include <algorithm>
#include <string_view>

#include "common.h"
#include "room.h"

namespace Somp {

namespace {

using std::chrono::milliseconds;
using std::chrono::seconds;

constexpr uint32_t kMaxSongs = 20;
constexpr size_t kOptions = 4;  // one for each color
constexpr uint32_t kMore = 0;   // the "song" of the option for four other ones, always the last: the orange button
constexpr size_t kAskFor = 24;  // songs, to have that many which everybody has notes for
constexpr auto kAnswerTime = seconds{5};
constexpr auto kVoteTime = seconds{20};
constexpr auto kLastLook = milliseconds{1200}; // at the votes, once all are there
constexpr auto kLoadTime = seconds{60};
// The games' own vote screen shows which song won before the next one starts: longer when it runs through several.
constexpr auto kReveal = milliseconds{3500};
constexpr auto kRevealOfSeveral = seconds{8};
static_assert(kAskFor <= kMaxShowSongs);

// Whether a song with these parts has one for the player of every slot.
bool Fits(uint32_t parts, const std::vector<uint32_t>& slots) {
    enum : uint32_t { Guitar = 1, Bass = 2, Drums = 4, Vocals = 16 };
    const auto in = [&](uint32_t slot) { return std::count(slots.begin(), slots.end(), slot); };
    const auto guitars = ((parts & Guitar) != 0) + ((parts & Bass) != 0);
    return parts == 0 || (in(0) + in(3) <= guitars && (!in(1) || (parts & Drums)) && (!in(2) || (parts & Vocals)));
}

} // namespace

// Two Guitars, where the bass has the guitar's notes, must be the same in every game, as each says what was hit by the
// notes' numbers. One player's switch is the band's, once every game can be told; not in the middle of a song.
bool Room::OnTwoGuitars(RakNet::BitStream& data, MemberEntry& member) {
    ShowLength message;
    if (!Read(data, message)) {
        return false;
    }
    member.two_guitars = message.songs != 0;
    if (!In(Stage::InGame)) {
        const auto all = Band();
        band_two_guitars =
            std::all_of(all.begin(), all.end(), [](const auto* each) { return each->two_guitars.has_value(); }) &&
            std::any_of(all.begin(), all.end(), [](const auto* each) { return each->two_guitars == true; });
    }
    SendNumbers("RB4PC_BandTwoGuitars", {band_two_guitars});
    return true;
}

// Every game draws all of the band's tracks, each in its own player's colors. Told to the others whenever a game says its
// own (every few seconds), so that a place in the band that has changed is right again soon.
bool Room::OnNoteColors(RakNet::BitStream& data, MemberEntry& member) {
    NoteColors message;
    if (!Read(data, message)) {
        return false;
    }
    member.note_colors = message;
    for (const MemberEntry* to : Band()) {
        ShowNumbers others;
        for (const MemberEntry* each : Band()) {
            if (each == to) {
                continue;
            }
            others.push_back(PlayerOf(*each)->slot);
            others.insert(others.end(), each->note_colors.lanes.begin(), each->note_colors.lanes.end());
        }
        SendNumbers("RB4PC_BandNoteColors", others, to->peer);
    }
    return true;
}

bool Room::OnShowMessage(std::string_view name, RakNet::BitStream& data, MemberEntry& member) {
    if (name == "RB4PC_NoteColors") {
        return OnNoteColors(data, member);
    }
    if (name == "RB4PC_TwoGuitars") {
        return OnTwoGuitars(data, member);
    }
    if (name == "RB4PC_Show") {
        ShowLength message;
        if (!Read(data, message) || message.songs > kMaxSongs) {
            return false;
        }
        member.show_songs = message.songs;
        if (show.on && IsLeader(member)) {
            show.songs = message.songs; // 0: this song is its last
        }
        return true;
    }
    if (name == "RB4PC_ShowMore") {
        ShowLength message;
        if (!Read(data, message)) {
            return false;
        }
        member.shows_more = message.songs != 0;
        return true;
    }
    const bool asked = name == "RB4PC_ShowSongs";
    if (!asked && name != "RB4PC_ShowVote") {
        return false;
    }
    if (asked) {
        ShowSongs message;
        if (!Read(data, message) || message.vote != show_vote || show.step != Show::Step::Asking ||
            message.songs.size() != show.asked.size()) {
            return false;
        }
        member.show_known = std::move(message.songs);
        return true;
    }
    ShowVote message;
    if (!Read(data, message) || message.vote != show_vote || show.step != Show::Step::Voting ||
        message.option >= show.options.size() || !PlayerOf(member)) {
        return false;
    }
    if (member.show_vote != message.option) { // it can be changed until the end
        member.show_vote = message.option;
        SendVote(kUnset);
        Emit("show_vote", session,
             PlayerField(member.peer) + TextField("song", show.options[message.option].name));
    }
    return true;
}

// Each number as four bytes, the first one the highest: the game's side reads them without the game's code.
void Room::SendNumbers(const char* name, const ShowNumbers& numbers, RakNet::RakNetGUID to) {
    RakNet::BitStream data;
    for (const uint32_t number : numbers) {
        const unsigned char bytes[]{static_cast<unsigned char>(number >> 24), static_cast<unsigned char>(number >> 16),
                                    static_cast<unsigned char>(number >> 8), static_cast<unsigned char>(number)};
        data.WriteBits(bytes, 32, true);
    }
    rpc.Signal(name, &data, HIGH_PRIORITY, RELIABLE_ORDERED, 0, to, false, false);
}

void Room::SendNumbers(const char* name, const ShowNumbers& numbers) {
    for (const MemberEntry* member : Band()) {
        SendNumbers(name, numbers, member->peer);
    }
}

// The band is in the library, from the green room. The leader's game says whether for a show.
void Room::StartShow() {
    show = {};
    const uint32_t songs = members.front().show_songs.value_or(0);
    if (songs == 0) {
        return;
    }
    for (const MemberEntry* member : Band()) {
        if (!member->show_songs) {
            Emit("show_refused", session,
                 PlayerField(member->peer) + TextField("name", member->join.name) +
                     ",\"reason\":\"this player's game is an older one\"");
            return;
        }
    }
    show.on = true;
    show.songs = songs;
    show.venue = random();
    Emit("show", session, "\"songs\":" + std::to_string(songs));
}

// Which songs the band could play next. The server knows only their numbers: the games say their names, and which
// instruments they have notes for.
void Room::AskShowSongs() {
    const auto pick = [&] {
        SongIds past = show.past;
        past.insert(past.end(), show.skipped.begin(), show.skipped.end());
        std::sort(past.begin(), past.end());
        show.asked.clear();
        std::set_difference(shared.begin(), shared.end(), past.begin(), past.end(),
                            std::back_inserter(show.asked));
    };
    pick();
    if (show.asked.empty()) { // all offered
        show.skipped.clear();
        pick();
    }
    if (show.asked.empty()) { // all played: from the start again
        show.past.clear();
        pick();
    }
    std::shuffle(show.asked.begin(), show.asked.end(), random);
    show.asked.resize(std::min(show.asked.size(), kAskFor));
    show.options.clear();
    show.step = Show::Step::Asking;
    show.until = Clock::now() + kAnswerTime;
    ShowNumbers message{++show_vote, static_cast<uint32_t>(show.asked.size())};
    message.insert(message.end(), show.asked.begin(), show.asked.end());
    for (MemberEntry& member : members) {
        member.show_known.clear();
        member.show_vote.reset();
    }
    SendNumbers("RB4PC_ShowAsk", message);
}

void Room::OfferShowSongs() {
    const auto band_members = Band();
    std::vector<uint32_t> slots;
    for (const MemberEntry* member : band_members) {
        slots.push_back(PlayerOf(*member)->slot);
    }
    // First those that everybody can play; without any, all that somebody knows.
    for (const bool all_fit : {true, false}) {
        for (size_t i = 0; i < show.asked.size() && show.options.size() < kOptions; ++i) {
            Show::Option option{.song = show.asked[i]};
            uint32_t parts = 0;
            for (const MemberEntry* member : band_members) {
                if (i < member->show_known.size()) {
                    const ShowSongs::Known& known = member->show_known[i];
                    parts |= known.parts;
                    option.name = option.name.empty() ? known.name : option.name;
                }
            }
            if (!option.name.empty() && (Fits(parts, slots) || !all_fit)) {
                show.options.push_back(std::move(option));
            }
        }
        if (!show.options.empty()) {
            break;
        }
    }
    if (show.options.empty()) {
        Emit("show_stopped", session, "\"reason\":\"no game named its songs\"");
        BackToGreenRoom(kNobody, GreenRoomReason::Error);
        return;
    }
    // "More", when there are others and every game can show it.
    if (shared.size() > show.options.size() &&
        std::all_of(band_members.begin(), band_members.end(), [](const auto* m) { return m->shows_more; })) {
        show.options.push_back({.song = kMore, .name = "More"});
    }
    show.step = Show::Step::Voting;
    show.until = Clock::now() + kVoteTime;
    SendVote(kUnset);
}

// Where the vote is. `winner`: the option that won, which ends it.
void Room::SendVote(uint32_t winner) {
    const auto left = std::chrono::duration_cast<milliseconds>(show.until - Clock::now()).count();
    ShowNumbers message{show_vote, show.played + 1, show.songs, static_cast<uint32_t>(std::max<int64_t>(left, 0)),
                        winner, static_cast<uint32_t>(show.options.size())};
    for (size_t i = 0; i < show.options.size(); ++i) {
        const auto votes = std::count_if(members.begin(), members.end(), [&](const MemberEntry& m) {
            return m.show_vote == i && PlayerOf(m);
        });
        message.push_back(show.options[i].song);
        message.push_back(static_cast<uint32_t>(votes));
    }
    SendNumbers("RB4PC_ShowVoting", message);
    // Whose votes they are, for the games' own vote screen: the player's place in the band and the option. A message of
    // its own: a game that does not know it passes over it.
    ShowNumbers voters{show_vote};
    for (const MemberEntry* member : Band()) {
        if (member->show_vote) {
            voters.push_back(PlayerOf(*member)->slot);
            voters.push_back(static_cast<uint32_t>(*member->show_vote));
        }
    }
    SendNumbers("RB4PC_ShowVoters", voters);
}

// The one with the most votes, or one of those; without a vote, any.
void Room::EndVote() {
    std::vector<size_t> votes(show.options.size());
    for (const MemberEntry* member : Band()) {
        if (member->show_vote) {
            ++votes[*member->show_vote];
        }
    }
    const size_t most = *std::max_element(votes.begin(), votes.end());
    std::vector<size_t> first;
    for (size_t i = 0; i < votes.size(); ++i) {
        if (votes[i] == most && (most > 0 || show.options[i].song != kMore)) {
            first.push_back(i);
        }
    }
    const size_t winner = first[random() % first.size()];
    const Show::Option& option = show.options[winner];
    const bool more = option.song == kMore;
    if (!more) {
        show.past.push_back(option.song);
        show.skipped.clear();
    }
    show.step = Show::Step::Revealing;
    show.winner = winner;
    show.until = Clock::now() + (votes.size() - std::count(votes.begin(), votes.end(), 0) > 1
                                     ? milliseconds{kRevealOfSeveral}
                                     : kReveal);
    SendVote(static_cast<uint32_t>(winner));
    if (more) {
        Emit("show_more", session, "\"votes\":" + std::to_string(most));
        return;
    }
    Emit("show_song", session,
         "\"song\":" + JsonString(LogSafe(option.name)) + Number("id", option.song) + Number("votes", most) +
             Number("place", show.played + 1) + Number("of", show.songs));
}

void Room::LoadShowSong() {
    const Show::Option& option = show.options[show.winner];
    if (option.song == kMore) {
        for (const Show::Option& each : show.options) {
            if (each.song != kMore) {
                show.skipped.push_back(each.song);
            }
        }
        AskShowSongs();
        return;
    }
    show.step = Show::Step::Loading;
    show.until = Clock::now() + kLoadTime;
    setlist = {{option.name, option.song, members.front().join.account}};
    NewSetlist(); // each game loads it, and Proceed goes on
}

void Room::EndShow() {
    SendNumbers("RB4PC_ShowOver", {show.played, show.songs, static_cast<uint32_t>(show.score)});
    Emit("show_over", session,
         "\"played\":" + std::to_string(show.played) + Number("of", show.songs) + Number("score", show.score));
    show = {};
}

void Room::PollShow() {
    if (!show.on || !In(Stage::SongLibrary) || show.step == Show::Step::None) {
        return;
    }
    const auto band_members = Band();
    const auto now = Clock::now();
    const auto all = [&](auto&& test) {
        return std::all_of(band_members.begin(), band_members.end(), test);
    };
    if (show.step == Show::Step::Asking) {
        if (now >= show.until || all([&](const auto* m) { return m->show_known.size() == show.asked.size(); })) {
            OfferShowSongs();
        }
    } else if (show.step == Show::Step::Voting) {
        if (now >= show.until) {
            EndVote();
        } else if (show.until - now > kLastLook && all([](const auto* m) { return m->show_vote.has_value(); })) {
            show.until = now + kLastLook;
            SendVote(kUnset);
        }
    } else if (show.step == Show::Step::Revealing) {
        if (now >= show.until) {
            LoadShowSong();
        }
    } else if (now >= show.until) { // somebody's game does not load it
        setlist.clear();
        NewSetlist();
        AskShowSongs();
    }
}

} // namespace Somp
