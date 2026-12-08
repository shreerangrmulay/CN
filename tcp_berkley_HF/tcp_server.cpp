// Compile: g++ tcp_server.cpp -o tcp_server.exe -lws2_32
// Run:     .\tcp_server.exe
#include <iostream>
#include <fstream>
#include <cstring>
#include <winsock2.h>
#include <ws2tcpip.h>

using namespace std;

int main() {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        cout << "WSAStartup failed.\n";
        return 1;
    }

    // 1. socket() - Create TCP stream socket
    SOCKET serverSock = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSock == INVALID_SOCKET) {
        cout << "Socket creation failed: " << WSAGetLastError() << "\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in servAddr{}, cliAddr{};
    servAddr.sin_family = AF_INET;
    servAddr.sin_addr.s_addr = INADDR_ANY;
    servAddr.sin_port = htons(9090);

    // 2. bind() - Bind socket to port 9090
    if (bind(serverSock, (struct sockaddr*)&servAddr, sizeof(servAddr)) == SOCKET_ERROR) {
        cout << "Bind failed: " << WSAGetLastError() << "\n";
        closesocket(serverSock);
        WSACleanup();
        return 1;
    }

    // 3. listen() - Put socket in passive listening state
    if (listen(serverSock, 5) == SOCKET_ERROR) {
        cout << "Listen failed: " << WSAGetLastError() << "\n";
        closesocket(serverSock);
        WSACleanup();
        return 1;
    }

    cout << "[TCP SERVER] Listening on TCP port 9090...\n";

    // 4. accept() - Complete 3-way handshake with incoming peer
    int cliLen = sizeof(cliAddr);
    SOCKET clientSock = accept(serverSock, (struct sockaddr*)&cliAddr, &cliLen);
    if (clientSock == INVALID_SOCKET) {
        cout << "Accept failed: " << WSAGetLastError() << "\n";
        closesocket(serverSock);
        WSACleanup();
        return 1;
    }

    cout << "[TCP SERVER] Connected to Peer: " << inet_ntoa(cliAddr.sin_addr) << "\n\n";

    // --- PART (a): Say Hello to Each Other ---
    char buffer[1024] = {0};
    int bytesRecv = recv(clientSock, buffer, sizeof(buffer) - 1, 0);
    if (bytesRecv > 0) {
        buffer[bytesRecv] = '\0';
        cout << "[PART A - HELLO] Peer says: " << buffer << "\n";
    }

    const char* replyMsg = "Hello from Server (Peer B)! Connection established.";
    send(clientSock, replyMsg, strlen(replyMsg), 0);
    cout << "[PART A - HELLO] Sent reply: " << replyMsg << "\n\n";

    // --- PART (b): File Transfer ---
    // Receive file size first
    long long fileSize = 0;
    recv(clientSock, (char*)&fileSize, sizeof(fileSize), 0);
    cout << "[PART B - FILE] Receiving file (" << fileSize << " bytes)...\n";

    ofstream outFile("received_sample.txt", ios::binary);
    long long totalReceived = 0;
    while (totalReceived < fileSize) {
        int chunk = recv(clientSock, buffer, sizeof(buffer), 0);
        if (chunk <= 0) break;
        outFile.write(buffer, chunk);
        totalReceived += chunk;
    }
    outFile.close();

    cout << "[PART B - FILE] File saved as 'received_sample.txt' ("
         << totalReceived << " bytes received).\n";

    // 5. closesocket() - Trigger TCP FIN teardown
    closesocket(clientSock);
    closesocket(serverSock);
    WSACleanup();
    return 0;
}