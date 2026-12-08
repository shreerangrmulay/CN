// Compile: g++ gbn_sender.cpp -o gbn_sender.exe -lws2_32
// Run:     .\gbn_sender.exe 127.0.0.1
#include <iostream>
#include <vector>
#include <string>
#include <cstring>
#include <algorithm>
#include <winsock2.h>
#include <ws2tcpip.h>

using namespace std;

struct Packet {
    int type;       // 0 = DATA, 1 = ACK
    int seq;        // Sequence number
    char data[64];
};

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

    // 2000 ms (2-second) retransmission timer
    DWORD timeout = 2000;
    setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));

    sockaddr_in servAddr{};
    servAddr.sin_family = AF_INET;
    servAddr.sin_port = htons(8081);
    servAddr.sin_addr.s_addr = inet_addr(destIP);

    vector<string> frames = {
        "Frame_0", "Frame_1", "Frame_2", "Frame_3", "Frame_4", "Frame_5"
    };
    int totalFrames = static_cast<int>(frames.size());
    int windowSize = 3; // Sender Window Size N = 3
    int base = 0;       // Oldest unacknowledged frame
    int nextSeqNum = 0; // Next sequence number to send

    cout << "[GBN SENDER] Transmitting " << totalFrames << " frames to "
         << destIP << ":8081 (Window Size N = " << windowSize << ")\n";

    while (base < totalFrames) {
        // 1. Transmit all frames inside the current window [base, base + N - 1]
        while (nextSeqNum < base + windowSize && nextSeqNum < totalFrames) {
            Packet pkt{};
            pkt.type = 0;
            pkt.seq = nextSeqNum;
            strncpy(pkt.data, frames[nextSeqNum].c_str(), sizeof(pkt.data) - 1);

            sendto(sockfd, (char*)&pkt, sizeof(pkt), 0,
                   (struct sockaddr*)&servAddr, sizeof(servAddr));
            cout << "[GBN SENDER] Sent Frame -> Seq: " << pkt.seq
                 << " | Payload: \"" << pkt.data << "\" | Window: ["
                 << base << ".." << min(base + windowSize - 1, totalFrames - 1) << "]\n";

            nextSeqNum++;
            Sleep(300); // Small spacing so Wireshark captures distinct timestamps
        }

        // 2. Wait for Cumulative ACK
        Packet ack{};
        int len = sizeof(servAddr);
        int n = recvfrom(sockfd, (char*)&ack, sizeof(ack), 0,
                         (struct sockaddr*)&servAddr, &len);

        if (n == SOCKET_ERROR) {
            // Timeout: Go-Back-N resets nextSeqNum back to 'base'
            cout << "\n[GBN SENDER] TIMEOUT on Seq " << base
                 << "! Going back to retransmit window from Seq " << base << "...\n";
            nextSeqNum = base;
        } else if (ack.type == 1) {
            cout << "[GBN SENDER] Received Cumulative " << ack.data
                 << " (Acknowledges up to Seq " << ack.seq - 1 << ")\n";
            if (ack.seq > base) {
                base = ack.seq; // Slide window forward
                cout << "[GBN SENDER] Window slid -> New base: " << base << "\n\n";
            }
        }
    }

    // Send termination frame
    Packet endPkt{};
    endPkt.type = 0;
    endPkt.seq = nextSeqNum;
    strcpy(endPkt.data, "EXIT");
    sendto(sockfd, (char*)&endPkt, sizeof(endPkt), 0,
           (struct sockaddr*)&servAddr, sizeof(servAddr));

    cout << "\n[GBN SENDER] All frames acknowledged. Transmission complete.\n";
    closesocket(sockfd);
    WSACleanup();
    return 0;
}