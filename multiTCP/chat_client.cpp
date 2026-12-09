// Compile: g++ chat_client.cpp -o chat_client.exe -lws2_32
// Run:     .\chat_client.exe 127.0.0.1
#define _WIN32_WINNT 0x0501
#include <iostream>
#include <string>
#include <cstring>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

using namespace std;

volatile bool isRunning = true;

// Background thread: continuously listens for incoming chat messages
DWORD WINAPI receiveMessages(LPVOID param) {
    SOCKET sock = *static_cast<SOCKET*>(param);
    char buffer[1024];

    while (isRunning) {
        memset(buffer, 0, sizeof(buffer));
        int bytesRecv = recv(sock, buffer, sizeof(buffer) - 1, 0);
        if (bytesRecv <= 0) {
            if (isRunning) {
                cout << "\n[CHAT CLIENT] Server closed the connection.\n";
                isRunning = false;
            }
            break;
        }
        cout << "\n" << buffer << "\n[Client You]: ";
        cout.flush();
    }
    return 0;
}

int main(int argc, char* argv[]) {
    const char* serverIP = (argc > 1) ? argv[1] : "127.0.0.1";

    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        cout << "WSAStartup failed.\n";
        return 1;
    }

    // 1. socket() - Create TCP stream socket
    SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET) {
        cout << "Socket creation failed: " << WSAGetLastError() << "\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in servAddr{};
    servAddr.sin_family = AF_INET;
    servAddr.sin_port = htons(9098);
    servAddr.sin_addr.s_addr = inet_addr(serverIP);

    // 2. connect() - Initiate TCP 3-way handshake
    if (connect(sock, (struct sockaddr*)&servAddr, sizeof(servAddr)) == SOCKET_ERROR) {
        cout << "Connect failed: " << WSAGetLastError() << "\n";
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    cout << "[CHAT CLIENT] Connected to " << serverIP << ":9098\n";
    cout << "Type messages anytime and press Enter (type /exit to quit):\n";

    // Start background receiver thread for full-duplex chat
    HANDLE hRecvThread = CreateThread(nullptr, 0, receiveMessages, &sock, 0, nullptr);

    string msg;
    while (isRunning) {
        cout << "[Client You]: ";
        if (!getline(cin, msg)) break;
        if (!isRunning) break;
        if (msg.empty()) continue;

        send(sock, msg.c_str(), static_cast<int>(msg.length()), 0);

        if (msg == "/exit") {
            isRunning = false;
            break;
        }
    }

    // 3. closesocket() - Initiate TCP FIN teardown
    closesocket(sock);
    if (hRecvThread) {
        WaitForSingleObject(hRecvThread, 500);
        CloseHandle(hRecvThread);
    }
    WSACleanup();
    return 0;
}