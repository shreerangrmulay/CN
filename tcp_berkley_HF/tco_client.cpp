// Compile: g++ tcp_client.cpp -o tcp_client.exe -lws2_32
// Run:     .\tcp_client.exe 127.0.0.1
#include <iostream>
#include <fstream>
#include <cstring>
#include <winsock2.h>
#include <ws2tcpip.h>

using namespace std;

int main(int argc, char* argv[]) {
    const char* serverIP = (argc > 1) ? argv[1] : "127.0.0.1";

    // Create a sample file to transfer if it doesn't exist
    {
        ofstream createSample("sample.txt");
        createSample << "Computer Networks Lab - Practical 10\n"
                     << "TCP Berkeley Socket File Transfer in Peer-to-Peer Mode.\n";
    }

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
    servAddr.sin_port = htons(9090);
    servAddr.sin_addr.s_addr = inet_addr(serverIP);

    // 2. connect() - Initiate TCP 3-way handshake (SYN -> SYN-ACK -> ACK)
    if (connect(sock, (struct sockaddr*)&servAddr, sizeof(servAddr)) == SOCKET_ERROR) {
        cout << "Connect failed: " << WSAGetLastError() << "\n";
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    cout << "[TCP CLIENT] Connected to " << serverIP << ":9090\n\n";

    // --- PART (a): Say Hello to Each Other ---
    const char* helloMsg = "Hello from Client (Peer A)!";
    send(sock, helloMsg, strlen(helloMsg), 0);
    cout << "[PART A - HELLO] Sent: " << helloMsg << "\n";

    char buffer[1024] = {0};
    int bytesRecv = recv(sock, buffer, sizeof(buffer) - 1, 0);
    if (bytesRecv > 0) {
        buffer[bytesRecv] = '\0';
        cout << "[PART A - HELLO] Peer replies: " << buffer << "\n\n";
    }

    Sleep(500); // Brief pause to clearly separate Part A and Part B in Wireshark

    // --- PART (b): File Transfer ---
    ifstream inFile("sample.txt", ios::binary | ios::ate);
    if (!inFile) {
        cout << "Failed to open sample.txt\n";
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    long long fileSize = inFile.tellg();
    inFile.seekg(0, ios::beg);

    // Send 8-byte file size header first
    send(sock, (char*)&fileSize, sizeof(fileSize), 0);
    cout << "[PART B - FILE] Sending 'sample.txt' (" << fileSize << " bytes)...\n";

    while (!inFile.eof()) {
        inFile.read(buffer, sizeof(buffer));
        streamsize bytesRead = inFile.gcount();
        if (bytesRead > 0) {
            send(sock, buffer, static_cast<int>(bytesRead), 0);
        }
    }
    inFile.close();
    cout << "[PART B - FILE] File transfer complete.\n";

    // 3. closesocket() - Initiate TCP connection termination (FIN-ACK)
    closesocket(sock);
    WSACleanup();
    return 0;
}