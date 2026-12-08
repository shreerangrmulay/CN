// Compile: g++ sender.cpp -o sender.exe -lws2_32
// Run:     .\sender.exe 127.0.0.1
#include <iostream>
#include <vector>
#include <string>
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

    // Configure 2000 ms (2-second) ARQ retransmission timer on Windows
    DWORD timeout = 2000;
    setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));

    sockaddr_in servAddr{};
    servAddr.sin_family = AF_INET;
    servAddr.sin_port = htons(8080);
    servAddr.sin_addr.s_addr = inet_addr(destIP);

    vector<string> messages = {"Frame_A", "Frame_B", "Frame_C", "Frame_D"};
    int seqNum = 0;

    cout << "[SENDER] Transmitting to " << destIP << ":8080 (1-Bit Sliding Window ARQ)\n";

    for (const string& msg : messages) {
        Packet pkt{}, ack{};
        pkt.type = 0;
        pkt.seq = seqNum;
        strncpy(pkt.data, msg.c_str(), sizeof(pkt.data) - 1);

        bool ackReceived = false;
        while (!ackReceived) {
            sendto(sockfd, (char*)&pkt, sizeof(pkt), 0,
                   (struct sockaddr*)&servAddr, sizeof(servAddr));
            cout << "\n[SENDER] Sent Frame -> Seq: " << pkt.seq
                 << " | Payload: \"" << pkt.data << "\"\n";

            int len = sizeof(servAddr);
            int n = recvfrom(sockfd, (char*)&ack, sizeof(ack), 0,
                             (struct sockaddr*)&servAddr, &len);

            if (n == SOCKET_ERROR) {
                cout << "[SENDER] TIMEOUT! No ACK received. Retransmitting Seq "
                     << pkt.seq << "...\n";
            } else if (ack.type == 1 && ack.seq == (1 - seqNum)) {
                cout << "[SENDER] Received valid " << ack.data
                     << ". Sliding window to Seq " << (1 - seqNum) << ".\n";
                seqNum = 1 - seqNum;
                ackReceived = true;
            } else {
                cout << "[SENDER] Ignored unexpected ACK (Seq: " << ack.seq << ").\n";
            }
        }
        Sleep(1000); // 1000 ms pause between frames for clean Wireshark timestamps
    }

    Packet endPkt{};
    endPkt.type = 0;
    endPkt.seq = seqNum;
    strcpy(endPkt.data, "EXIT");
    sendto(sockfd, (char*)&endPkt, sizeof(endPkt), 0, (struct sockaddr*)&servAddr, sizeof(servAddr));

    closesocket(sockfd);
    WSACleanup();
    return 0;
}