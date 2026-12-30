// Connects to a somp_server room as the game does, encrypted with the room's public key, and stays a moment.
//     connect_test <port> <the room's public key, base64>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include "MessageIdentifiers.h"
#include "RakPeerInterface.h"
#include "common.h"

int main(int argc, char** argv) {
    std::vector<unsigned char> key;
    if (argc != 3 || !Somp::Base64Decode(argv[2], key) || key.size() != Somp::kPublicKeyBytes) {
        std::puts("connect_test <port> <public key>");
        return 2;
    }
    RakNet::RakPeerInterface* const peer = RakNet::RakPeerInterface::GetInstance();
    RakNet::SocketDescriptor socket(0, "127.0.0.1");
    peer->Startup(1, &socket, 1);
    RakNet::PublicKey known;
    known.publicKeyMode = RakNet::PKM_USE_KNOWN_PUBLIC_KEY;
    known.remoteServerPublicKey = reinterpret_cast<char*>(key.data());
    peer->Connect("127.0.0.1", static_cast<unsigned short>(std::atoi(argv[1])), nullptr, 0, &known);
    bool connected = false;
    for (int i = 0; i < 700; ++i) {
        while (RakNet::Packet* const packet = peer->Receive()) {
            std::printf("message %d\n", packet->data[0]);
            connected |= packet->data[0] == ID_CONNECTION_REQUEST_ACCEPTED;
            if (packet->data[0] != ID_CONNECTION_REQUEST_ACCEPTED && packet->data[0] < ID_USER_PACKET_ENUM && !connected) {
                return 1;
            }
            if (packet->data[0] == ID_CONNECTION_LOST || packet->data[0] == ID_DISCONNECTION_NOTIFICATION) {
                std::puts("lost");
                return 1;
            }
            peer->DeallocatePacket(packet);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    std::puts(connected ? "connected, and stayed" : "no connection");
    peer->Shutdown(300);
    RakNet::RakPeerInterface::DestroyInstance(peer);
    return connected ? 0 : 1;
}
