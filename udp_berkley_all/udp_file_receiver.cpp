// Compile: g++ udp_file_receiver.cpp -o udp_file_receiver.exe -lws2_32
// Run:     .\udp_file_receiver.exe
#define _WIN32_WINNT 0x0501
#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
#include <winsock2.h>
#include <ws2tcpip.h>

using namespace std;

const int CHUNK_SIZE = 1024;

#pragma pack(push, 1)
struct UdpPacket {
    int type;               // 0 = START_META, 1 = DATA_CHUNK, 2 = END_FILE, 3 = ACK, 4 = EXIT
    int seq;                // Chunk sequence number
    int dataLen;            // Valid payload bytes in data[]
    char category[16];      // "SCRIPT", "TEXT", "AUDIO", "VIDEO"
    char fileName[64];      // Original filename
    char data[CHUNK_SIZE];  // File payload chunk
};
#pragma pack(pop)

int main() {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        cout << "WSAStartup failed.\n";
        return 1;
    }

    // 1. socket() - Create UDP datagram socket (SOCK_DGRAM)
    SOCKET sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd == INVALID_SOCKET) {
        cout << "Socket creation failed: " << WSAGetLastError() << "\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in servAddr{}, cliAddr{};
    servAddr.sin_family = AF_INET;
    servAddr.sin_addr.s_addr = INADDR_ANY;
    servAddr.sin_port = htons(9095);

    // 2. bind() - Bind UDP socket to port 9095
    if (bind(sockfd, (struct sockaddr*)&servAddr, sizeof(servAddr)) == SOCKET_ERROR) {
        cout << "Bind failed: " << WSAGetLastError() << "\n";
        closesocket(sockfd);
        WSACleanup();
        return 1;
    }

    cout << "[UDP RECEIVER] Listening on UDP port 9095 (Script, Text, Audio, Video)...\n";

    ofstream outFile;
    string currentOutName;
    int expectedSeq = 0;
    long long totalBytesReceived = 0;

    while (true) {
        UdpPacket pkt{}, ack{};
        int cliLen = sizeof(cliAddr);

        // 3. recvfrom() - Receive discrete UDP datagram
        int n = recvfrom(sockfd, (char*)&pkt, sizeof(pkt), 0,
                         (struct sockaddr*)&cliAddr, &cliLen);
        if (n <= 0) continue;

        if (pkt.type == 4) { // EXIT
            cout << "\n[UDP RECEIVER] Session terminated by Peer ("
                 << inet_ntoa(cliAddr.sin_addr) << ").\n";
            break;
        }

        if (pkt.type == 0) { // START_META
            if (outFile.is_open()) outFile.close();
            currentOutName = string("recv_") + pkt.fileName;
            outFile.open(currentOutName.c_str(), ios::binary);
            expectedSeq = 0;
            totalBytesReceived = 0;

            cout << "\n[UDP RECEIVER] Starting [" << pkt.category << "] transfer -> \""
                 << currentOutName << "\" from " << inet_ntoa(cliAddr.sin_addr) << "\n";

            ack.type = 3;
            ack.seq = 0;
            sendto(sockfd, (char*)&ack, sizeof(ack), 0, (struct sockaddr*)&cliAddr, cliLen);
        }
        else if (pkt.type == 1) { // DATA_CHUNK
            if (pkt.seq == expectedSeq && outFile.is_open()) {
                outFile.write(pkt.data, pkt.dataLen);
                totalBytesReceived += pkt.dataLen;
                expectedSeq++;
            }
            // Send ACK for received sequence number (handles duplicate retransmissions cleanly)
            ack.type = 3;
            ack.seq = pkt.seq;
            sendto(sockfd, (char*)&ack, sizeof(ack), 0, (struct sockaddr*)&cliAddr, cliLen);
        }
        else if (pkt.type == 2) { // END_FILE
            if (outFile.is_open()) {
                outFile.close();
            }
            cout << "[UDP RECEIVER] Completed \"" << currentOutName
                 << "\" (" << totalBytesReceived << " bytes, "
                 << expectedSeq << " datagrams).\n";

            ack.type = 3;
            ack.seq = pkt.seq;
            sendto(sockfd, (char*)&ack, sizeof(ack), 0, (struct sockaddr*)&cliAddr, cliLen);
        }
    }

    // 4. closesocket()
    closesocket(sockfd);
    WSACleanup();
    return 0;
}