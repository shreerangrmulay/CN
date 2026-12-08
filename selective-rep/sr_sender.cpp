// Compile: g++ sr_sender.cpp -o sr_sender.exe -lws2_32
// Run:     .\sr_sender.exe 127.0.0.1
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

void sendFrame(SOCKET sockfd, sockaddr_in& servAddr, int seq, const string& payload, bool isRetransmit) {
    Packet pkt{};
    pkt.type = 0;
    pkt.seq = seq;
    strncpy(pkt.data, payload.c_str(), sizeof(pkt.data) - 1);

    sendto(sockfd, (char*)&pkt, sizeof(pkt), 0,
           (struct sockaddr*)&servAddr, sizeof(servAddr));

    cout << "[SR SENDER] " << (isRetransmit ? "SELECTIVE RETRANSMIT" : "Sent Frame")
         << " -> Seq: " << pkt.seq << " | Payload: \"" << pkt.data << "\"\n";
}

int main(int argc, char* argv[]) {
    const char* destIP = (argc > 1) ? argv[1] : "127.0.0.1";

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

    // 1500 ms per-frame timeout
    DWORD timeout = 1500;
    setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));

    sockaddr_in servAddr{};
    servAddr.sin_family = AF_INET;
    servAddr.sin_port = htons(8082);
    servAddr.sin_addr.s_addr = inet_addr(destIP);

    vector<string> frames = {
        "Frame_0", "Frame_1", "Frame_2", "Frame_3", "Frame_4", "Frame_5"
    };
    int totalFrames = static_cast<int>(frames.size());
    int windowSize = 3; // Sender Window Size N = 3
    int base = 0;
    int nextSeqNum = 0;
    vector<bool> acked(totalFrames, false);

    cout << "[SR SENDER] Transmitting " << totalFrames << " frames to "
         << destIP << ":8082 (Window Size N = " << windowSize << ")\n\n";

    while (base < totalFrames) {
        // 1. Send all unsent frames inside current window [base, base + N - 1]
        while (nextSeqNum < base + windowSize && nextSeqNum < totalFrames) {
            sendFrame(sockfd, servAddr, nextSeqNum, frames[nextSeqNum], false);
            nextSeqNum++;
            Sleep(300);
        }

        // 2. Receive individual ACK or NAK
        Packet reply{};
        int len = sizeof(servAddr);
        int n = recvfrom(sockfd, (char*)&reply, sizeof(reply), 0,
                         (struct sockaddr*)&servAddr, &len);

        if (n == SOCKET_ERROR) {
            // Timeout: selectively retransmit ONLY the oldest unacknowledged frame (base)
            cout << "\n[SR SENDER] TIMEOUT on Seq " << base
                 << "! Selectively retransmitting ONLY Seq " << base << "...\n";
            sendFrame(sockfd, servAddr, base, frames[base], true);
        } else if (reply.type == 2) {
            // NAK received: selectively retransmit ONLY the requested frame
            cout << "[SR SENDER] Received " << reply.data
                 << "! Selectively retransmitting ONLY Seq " << reply.seq << "...\n";
            sendFrame(sockfd, servAddr, reply.seq, frames[reply.seq], true);
        } else if (reply.type == 1) {
            cout << "[SR SENDER] Received Individual " << reply.data << "\n";
            if (reply.seq >= base && reply.seq < totalFrames) {
                acked[reply.seq] = true;
            }
            // Slide base forward past all contiguous acknowledged frames
            while (base < totalFrames && acked[base]) {
                base++;
            }
            cout << "[SR SENDER] Active Window: [" << base
                 << ".." << min(base + windowSize - 1, totalFrames - 1) << "]\n\n";
        }
    }

    // Send termination packet
    Packet endPkt{};
    endPkt.type = 0;
    endPkt.seq = nextSeqNum;
    strcpy(endPkt.data, "EXIT");
    sendto(sockfd, (char*)&endPkt, sizeof(endPkt), 0,
           (struct sockaddr*)&servAddr, sizeof(servAddr));

    cout << "[SR SENDER] All frames selectively acknowledged. Transmission complete.\n";
    closesocket(sockfd);
    WSACleanup();
    return 0;
}