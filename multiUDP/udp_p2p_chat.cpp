// Compile: g++ udp_p2p_chat.cpp -o udp_p2p_chat.exe -lws2_32
// Run (Single PC - Terminal 1): .\udp_p2p_chat.exe 9099 127.0.0.1 9100
// Run (Single PC - Terminal 2): .\udp_p2p_chat.exe 9100 127.0.0.1 9099
// Run (Two Laptops on LAN):     .\udp_p2p_chat.exe 9099 <OTHER_LAPTOP_IP> 9099
#define _WIN32_WINNT 0x0501
#include <iostream>
#include <string>
#include <cstring>
#include <cstdlib>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

using namespace std;

volatile bool isRunning = true;

// Background thread: continuously receives UDP datagrams via recvfrom()
DWORD WINAPI receiveThread(LPVOID param) {
    SOCKET sockfd = *static_cast<SOCKET*>(param);
    char buffer[1024];
    sockaddr_in senderAddr{};
    int senderLen = sizeof(senderAddr);

    while (isRunning) {
        memset(buffer, 0, sizeof(buffer));
        int bytesRecv = recvfrom(sockfd, buffer, sizeof(buffer) - 1, 0,
                                 (struct sockaddr*)&senderAddr, &senderLen);
        if (bytesRecv <= 0) {
            if (!isRunning) break;
            continue;
        }

        string msg(buffer);
        string senderIP = inet_ntoa(senderAddr.sin_addr);
        int senderPort = ntohs(senderAddr.sin_port);

        if (msg == "/exit") {
            cout << "\n[PEER " << senderIP << ":" << senderPort << " left the chat.]\n[You]: ";
            cout.flush();
            continue;
        }

        cout << "\n[Peer " << senderIP << ":" << senderPort << "]: " << msg << "\n[You]: ";
        cout.flush();
    }
    return 0;
}

int main(int argc, char* argv[]) {
    if (argc < 4) {
        cout << "Usage: .\\udp_p2p_chat.exe <LOCAL_PORT> <PEER_IP> <PEER_PORT>\n";
        cout << "Example (Same PC):\n";
        cout << "  Terminal 1: .\\udp_p2p_chat.exe 9099 127.0.0.1 9100\n";
        cout << "  Terminal 2: .\\udp_p2p_chat.exe 9100 127.0.0.1 9099\n";
        return 1;
    }

    int localPort = atoi(argv[1]);
    const char* peerIP = argv[2];
    int peerPort = atoi(argv[3]);

    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        cout << "WSAStartup failed.\n";
        return 1;
    }

    // 1. socket() - Create connectionless UDP datagram socket (SOCK_DGRAM)
    SOCKET sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd == INVALID_SOCKET) {
        cout << "Socket creation failed: " << WSAGetLastError() << "\n";
        WSACleanup();
        return 1;
    }

    // 2. bind() - Bind local UDP port so this peer can receive datagrams anytime
    sockaddr_in localAddr{};
    localAddr.sin_family = AF_INET;
    localAddr.sin_addr.s_addr = INADDR_ANY;
    localAddr.sin_port = htons(static_cast<u_short>(localPort));

    if (bind(sockfd, (struct sockaddr*)&localAddr, sizeof(localAddr)) == SOCKET_ERROR) {
        cout << "Bind failed on port " << localPort << ": " << WSAGetLastError() << "\n";
        closesocket(sockfd);
        WSACleanup();
        return 1;
    }

    // Configure destination peer address structure
    sockaddr_in peerAddr{};
    peerAddr.sin_family = AF_INET;
    peerAddr.sin_port = htons(static_cast<u_short>(peerPort));
    peerAddr.sin_addr.s_addr = inet_addr(peerIP);

    cout << "=========================================================\n";
    cout << "  UDP P2P Multithreaded Chat Active\n";
    cout << "  Listening on Port : " << localPort << "\n";
    cout << "  Target Peer       : " << peerIP << ":" << peerPort << "\n";
    cout << "  Type messages and press Enter (/exit to quit)\n";
    cout << "=========================================================\n";

    // Spawn receiver thread for full-duplex asynchronous messaging
    HANDLE hRecv = CreateThread(nullptr, 0, receiveThread, &sockfd, 0, nullptr);

    // 3. Main thread continuously sends messages via sendto()
    string input;
    while (isRunning) {
        cout << "[You]: ";
        if (!getline(cin, input)) break;
        if (input.empty()) continue;

        sendto(sockfd, input.c_str(), static_cast<int>(input.length()), 0,
               (struct sockaddr*)&peerAddr, sizeof(peerAddr));

        if (input == "/exit") {
            isRunning = false;
            break;
        }
    }

    // 4. closesocket() - Close UDP socket (unblocks recvfrom in receiver thread)
    closesocket(sockfd);
    if (hRecv) {
        WaitForSingleObject(hRecv, 500);
        CloseHandle(hRecv);
    }
    WSACleanup();
    return 0;
}