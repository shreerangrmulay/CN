// Compile: g++ receiver.cpp -o receiver.exe -lws2_32
// Run:     .\receiver.exe
#include <iostream>
#include <cstring>
#include <winsock2.h>
#include <ws2tcpip.h>

#pragma comment(lib, "ws2_32.lib")

using namespace std;

struct Packet {
    int type;       // 0 = DATA, 1 = ACK
    int seq;        // 1-bit sequence/ack number (0 or 1)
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
    servAddr.sin_port = htons(8080);

    if (bind(sockfd, (struct sockaddr*)&servAddr, sizeof(servAddr)) == SOCKET_ERROR) {
        cout << "Bind failed: " << WSAGetLastError() << "\n";
        closesocket(sockfd);
        WSACleanup();
        return 1;
    }

    cout << "[RECEIVER] Listening on UDP port 8080 (1-Bit Sliding Window)...\n";

    int expectedSeq = 0;
    int recvCount = 0;
    bool simulatedLossDone = false;

    while (true) {
        Packet pkt{}, ack{};
        int len = sizeof(cliAddr);
        int n = recvfrom(sockfd, (char*)&pkt, sizeof(pkt), 0, (struct sockaddr*)&cliAddr, &len);
        if (n <= 0) continue;

        if (strcmp(pkt.data, "EXIT") == 0) {
            cout << "[RECEIVER] Session terminated by sender.\n";
            break;
        }

        recvCount++;
        cout << "\n[RECEIVER] Received Frame -> Seq: " << pkt.seq
             << " | Payload: \"" << pkt.data << "\"\n";

        if (recvCount == 2 && !simulatedLossDone) {
            simulatedLossDone = true;
            cout << "[RECEIVER] (Simulated ACK loss for Seq " << pkt.seq << ")\n";
            continue;
        }

        if (pkt.seq == expectedSeq) {
            cout << "[RECEIVER] In-order frame accepted. Delivering data.\n";
            expectedSeq = 1 - expectedSeq;
        } else {
            cout << "[RECEIVER] Duplicate frame discarded (Expected Seq: "
                 << expectedSeq << ").\n";
        }

        ack.type = 1;
        ack.seq = expectedSeq;
        snprintf(ack.data, sizeof(ack.data), "ACK_%d", ack.seq);

        sendto(sockfd, (char*)&ack, sizeof(ack), 0, (struct sockaddr*)&cliAddr, len);
        cout << "[RECEIVER] Sent " << ack.data << " (Next expected Seq: " << expectedSeq << ")\n";
    }

    closesocket(sockfd);
    WSACleanup();
    return 0;
}