// Compile: g++ sr_receiver.cpp -o sr_receiver.exe -lws2_32
// Run:     .\sr_receiver.exe
#include <iostream>
#include <vector>
#include <string>
#include <cstring>
#include <algorithm>
#include <winsock2.h>
#include <ws2tcpip.h>

using namespace std;

struct Packet {
    int type;       // 0 = DATA, 1 = ACK, 2 = NAK
    int seq;        // Frame sequence number
    char data[64];
};

int main() {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        cout << "WSAStartup failed.\n";
        return 1;
    }

    SOCKET sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd == INVALID_SOCKET) {
        cout << "Socket creation failed: " << WSAGetLastError() << "\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in servAddr{}, cliAddr{};
    servAddr.sin_family = AF_INET;
    servAddr.sin_addr.s_addr = INADDR_ANY;
    servAddr.sin_port = htons(8082);

    if (bind(sockfd, (struct sockaddr*)&servAddr, sizeof(servAddr)) == SOCKET_ERROR) {
        cout << "Bind failed: " << WSAGetLastError() << "\n";
        closesocket(sockfd);
        WSACleanup();
        return 1;
    }

    const int WINDOW_SIZE = 3;
    const int MAX_FRAMES = 16;
    vector<bool> received(MAX_FRAMES, false);
    vector<string> buffer(MAX_FRAMES, "");

    int rcvBase = 0;
    bool simulatedDropDone = false;
    bool nakSentForMissing = false;

    cout << "[SR RECEIVER] Listening on UDP port 8082 (Receiver Window N = "
         << WINDOW_SIZE << ")...\n";

    while (true) {
        Packet pkt{}, reply{};
        int len = sizeof(cliAddr);
        int n = recvfrom(sockfd, (char*)&pkt, sizeof(pkt), 0,
                         (struct sockaddr*)&cliAddr, &len);
        if (n <= 0) continue;

        if (strcmp(pkt.data, "EXIT") == 0) {
            cout << "\n[SR RECEIVER] Session terminated by sender.\n";
            break;
        }

        // Simulate single frame loss on Seq 2 to demonstrate Selective Repeat
        if (pkt.seq == 2 && !simulatedDropDone) {
            simulatedDropDone = true;
            cout << "\n[SR RECEIVER] (Simulated packet drop for Frame Seq " << pkt.seq << ")\n";
            continue;
        }

        cout << "\n[SR RECEIVER] Received Frame -> Seq: " << pkt.seq
             << " | Payload: \"" << pkt.data << "\" | Window: ["
             << rcvBase << ".." << (rcvBase + WINDOW_SIZE - 1) << "]\n";

        if (pkt.seq >= rcvBase && pkt.seq < rcvBase + WINDOW_SIZE) {
            if (!received[pkt.seq]) {
                received[pkt.seq] = true;
                buffer[pkt.seq] = pkt.data;
                if (pkt.seq == rcvBase) {
                    cout << "[SR RECEIVER] In-order frame accepted.\n";
                } else {
                    cout << "[SR RECEIVER] Out-of-order frame BUFFERED in slot " << pkt.seq << ".\n";
                }
            } else {
                cout << "[SR RECEIVER] Duplicate frame ignored.\n";
            }

            // If a gap exists at rcvBase and NAK hasn't been sent yet, send NAK_rcvBase
            if (pkt.seq > rcvBase && !received[rcvBase] && !nakSentForMissing) {
                nakSentForMissing = true;
                Packet nak{};
                nak.type = 2;
                nak.seq = rcvBase;
                snprintf(nak.data, sizeof(nak.data), "NAK_%d", nak.seq);
                sendto(sockfd, (char*)&nak, sizeof(nak), 0,
                       (struct sockaddr*)&cliAddr, len);
                cout << "[SR RECEIVER] Gap detected! Sent " << nak.data
                     << " to request missing Seq " << rcvBase << ".\n";
            }

            // Always send individual ACK for the valid received frame
            reply.type = 1;
            reply.seq = pkt.seq;
            snprintf(reply.data, sizeof(reply.data), "ACK_%d", reply.seq);
            sendto(sockfd, (char*)&reply, sizeof(reply), 0,
                   (struct sockaddr*)&cliAddr, len);
            cout << "[SR RECEIVER] Sent Individual " << reply.data << "\n";

            // Deliver contiguous buffered frames and slide receiver window
            while (rcvBase < MAX_FRAMES && received[rcvBase]) {
                cout << "[SR RECEIVER] Delivered \"" << buffer[rcvBase]
                     << "\" (Seq " << rcvBase << ") to upper layer.\n";
                rcvBase++;
                nakSentForMissing = false;
            }
            cout << "[SR RECEIVER] Current Window: [" << rcvBase
                 << ".." << (rcvBase + WINDOW_SIZE - 1) << "]\n";
        } else if (pkt.seq < rcvBase) {
            // Re-ACK already delivered frames in case previous ACK was lost
            reply.type = 1;
            reply.seq = pkt.seq;
            snprintf(reply.data, sizeof(reply.data), "ACK_%d", reply.seq);
            sendto(sockfd, (char*)&reply, sizeof(reply), 0,
                   (struct sockaddr*)&cliAddr, len);
            cout << "[SR RECEIVER] Re-sent " << reply.data << " for past frame.\n";
        }
    }

    closesocket(sockfd);
    WSACleanup();
    return 0;
}