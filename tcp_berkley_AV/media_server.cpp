// Compile: g++ media_server.cpp -o media_server.exe -lws2_32
// Run:     .\media_server.exe
#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
#include <winsock2.h>
#include <ws2tcpip.h>

using namespace std;

#pragma pack(push, 1)
struct FileHeader {
    char mediaType[16];     // "AUDIO" or "VIDEO"
    char fileName[128];     // Original filename
    long long fileSize;     // Exact size in bytes
};
#pragma pack(pop)

// Helper to receive exact number of bytes over TCP stream
bool recvExact(SOCKET sock, char* buf, int totalBytes) {
    int received = 0;
    while (received < totalBytes) {
        int n = recv(sock, buf + received, totalBytes - received, 0);
        if (n <= 0) return false;
        received += n;
    }
    return true;
}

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
    servAddr.sin_port = htons(9092);

    // 2. bind()
    if (bind(serverSock, (struct sockaddr*)&servAddr, sizeof(servAddr)) == SOCKET_ERROR) {
        cout << "Bind failed: " << WSAGetLastError() << "\n";
        closesocket(serverSock);
        WSACleanup();
        return 1;
    }

    // 3. listen()
    if (listen(serverSock, 5) == SOCKET_ERROR) {
        cout << "Listen failed: " << WSAGetLastError() << "\n";
        closesocket(serverSock);
        WSACleanup();
        return 1;
    }

    cout << "[MEDIA SERVER] Listening on TCP port 9092 (Audio & Video Transfer)...\n";

    // 4. accept()
    int cliLen = sizeof(cliAddr);
    SOCKET clientSock = accept(serverSock, (struct sockaddr*)&cliAddr, &cliLen);
    if (clientSock == INVALID_SOCKET) {
        cout << "Accept failed: " << WSAGetLastError() << "\n";
        closesocket(serverSock);
        WSACleanup();
        return 1;
    }

    cout << "[MEDIA SERVER] Connected to Peer: " << inet_ntoa(cliAddr.sin_addr) << "\n\n";

    const int CHUNK_SIZE = 4096;
    char buffer[CHUNK_SIZE];

    while (true) {
        FileHeader header{};
        if (!recvExact(clientSock, (char*)&header, sizeof(header))) {
            cout << "[MEDIA SERVER] Peer disconnected.\n";
            break;
        }

        if (strcmp(header.mediaType, "EXIT") == 0) {
            cout << "[MEDIA SERVER] Transfer session completed by peer.\n";
            break;
        }

        string outName = string("received_") + header.fileName;
        cout << "[MEDIA SERVER] Incoming [" << header.mediaType << "] File: \""
             << header.fileName << "\" (" << header.fileSize << " bytes)\n";

        ofstream outFile(outName, ios::binary);
        long long totalReceived = 0;

        while (totalReceived < header.fileSize) {
            long long remaining = header.fileSize - totalReceived;
            int toRead = (remaining < CHUNK_SIZE) ? static_cast<int>(remaining) : CHUNK_SIZE;

            int bytesRead = recv(clientSock, buffer, toRead, 0);
            if (bytesRead <= 0) break;

            outFile.write(buffer, bytesRead);
            totalReceived += bytesRead;
        }
        outFile.close();

        cout << "[MEDIA SERVER] Saved as \"" << outName << "\" ("
             << totalReceived << "/" << header.fileSize << " bytes).\n";

        // Send confirmation ACK string back to client
        string ackMsg = "ACK: Received " + outName + " (" + to_string(totalReceived) + " bytes)";
        send(clientSock, ackMsg.c_str(), static_cast<int>(ackMsg.length()), 0);
        cout << "[MEDIA SERVER] Sent confirmation to Peer.\n\n";
    }

    // 5. closesocket()
    closesocket(clientSock);
    closesocket(serverSock);
    WSACleanup();
    return 0;
}