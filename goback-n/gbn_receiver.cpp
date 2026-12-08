// Compile: g++ gbn_receiver.cpp -o gbn_receiver.exe -lws2_32
// Run:     .\gbn_receiver.exe
#include <iostream>
#include <cstring>
#include <winsock2.h>
#include <ws2tcpip.h>

using namespace std;

struct Packet {
    int type;       // 0 = DATA, 1 = ACK
    int seq;        // Frame sequence number (DATA) or next expected seq (ACK)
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
    servAddr.sin_port = htons(8081);

    if (bind(sockfd, (struct sockaddr*)&servAddr, sizeof(servAddr)) == SOCKET_ERROR) {
        cout << "Bind failed: " << WSAGetLastError() << "\n";
        closesocket(sockfd);
        WSACleanup();
        return 1;
    }

    cout << "[GBN RECEIVER] Listening on UDP port 8081 (Receiver Window = 1)...\n";

    int expectedSeq = 0;
    bool simulatedDropDone = false;

    while (true) {
        Packet pkt{}, ack{};
        int len = sizeof(cliAddr);
        int n = recvfrom(sockfd, (char*)&pkt, sizeof(pkt), 0,
                         (struct sockaddr*)&cliAddr, &len);
        if (n <= 0) continue;

        if (strcmp(pkt.data, "EXIT") == 0) {
            cout << "\n[GBN RECEIVER] Session terminated by sender.\n";
            break;
        }

        // Simulate packet drop once on Seq 2 to trigger Go-Back-N retransmission
        if (pkt.seq == 2 && !simulatedDropDone) {
            simulatedDropDone = true;
            cout << "\n[GBN RECEIVER] (Simulated packet drop for Frame Seq " << pkt.seq << ")\n";
            continue;
        }

        cout << "\n[GBN RECEIVER] Received Frame -> Seq: " << pkt.seq
             << " | Payload: \"" << pkt.data << "\"\n";

        if (pkt.seq == expectedSeq) {
            cout << "[GBN RECEIVER] In-order frame accepted.\n";
            expectedSeq++;
        } else {
            cout << "[GBN RECEIVER] Out-of-order frame discarded! (Expected Seq: "
                 << expectedSeq << ")\n";
        }

        // Cumulative ACK: requests next expected sequence number
        ack.type = 1;
        ack.seq = expectedSeq;
        snprintf(ack.data, sizeof(ack.data), "ACK_%d", ack.seq);

        sendto(sockfd, (char*)&ack, sizeof(ack), 0,
               (struct sockaddr*)&cliAddr, len);
        cout << "[GBN RECEIVER] Sent Cumulative " << ack.data
             << " (Next expected: " << expectedSeq << ")\n";
    }

    closesocket(sockfd);
    WSACleanup();
    return 0;
}