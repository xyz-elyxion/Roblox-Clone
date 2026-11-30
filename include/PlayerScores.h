#pragma once

#include <cstring>
#include <map>
#include <vector>

#include "Network.h"

// The one number a world keeps for a player, as it travels. The server writes
// these frames and the client remembers what it was last told, and both sides do
// it through this header rather than through a struct copy in each of them: a
// score is the value a HUD draws, so the write and the read being the same code
// is the difference between a scoreboard that agrees with the server and one that
// quietly does not.
namespace linear {
namespace net {

inline std::vector<char> buildPlayerScorePacket(int playerId, int score) {
    PacketPlayerScore packet;
    packet.playerId = playerId;
    packet.score = score;
    return PacketProtocol::buildStructPacket(PacketType::PLAYER_SCORE, packet);
}

// Reads one score out of a frame's payload. False when the payload is too short
// to hold the pair, which is the only way this can fail: the fields are ints.
inline bool readPlayerScore(const char* payload, std::size_t size, int* playerId, int* score) {
    if (payload == nullptr || playerId == nullptr || score == nullptr ||
        size < sizeof(PacketPlayerScore)) {
        return false;
    }
    PacketPlayerScore packet;
    std::memcpy(&packet, payload, sizeof(packet));
    *playerId = packet.playerId;
    *score = packet.score;
    return true;
}

// The client's half: what it remembers for the player list. A frame it cannot read
// leaves the answer it already had alone.
inline bool applyPlayerScore(const char* payload, std::size_t size,
                             std::map<int, int>& scores) {
    int playerId = 0;
    int score = 0;
    if (!readPlayerScore(payload, size, &playerId, &score)) {
        return false;
    }
    scores[playerId] = score;
    return true;
}

// What the player list puts beside a name: the last value the server sent, or a
// zero for a player it has not been told about yet. The HUD and the tests ask the
// same question, so a scoreboard that draws the wrong number fails a test rather
// than a screenshot.
inline int scoreOf(const std::map<int, int>& scores, int playerId) {
    const auto found = scores.find(playerId);
    return found == scores.end() ? 0 : found->second;
}

}  // namespace net
}  // namespace linear
