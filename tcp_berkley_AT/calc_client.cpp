// Compile: g++ calc_client.cpp -o calc_client.exe -lws2_32
// Run:     .\calc_client.exe 127.0.0.1
#include <iostream>
#include <string>
#include <sstream>
#include <cstring>
#include <winsock2.h>
#include <ws2tcpip.h>

using namespace std;

int main(int argc, char* argv[]) {
    const char* serverIP = (argc > 1) ? argv[1] : "127.0.0.1";

    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        cout << "WSAStartup failed.\n";
        return 1;
    }

    // 1. socket()
    SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET) {
        cout << "Socket creation failed: " << WSAGetLastError() << "\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in servAddr{};
    servAddr.sin_family = AF_INET;
    servAddr.sin_port = htons(9091);
    servAddr.sin_addr.s_addr = inet_addr(serverIP);

    // 2. connect()
    if (connect(sock, (struct sockaddr*)&servAddr, sizeof(servAddr)) == SOCKET_ERROR) {
        cout << "Connect failed: " << WSAGetLastError() << "\n";
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    cout << "[CALC CLIENT] Connected to Server " << serverIP << ":9091\n";

    int choice;
    char buffer[1024];

    while (true) {
        cout << "\n--- Peer-to-Peer TCP Calculator ---\n";
        cout << "1. Arithmetic Calculation (+, -, *, /, %, ^)\n";
        cout << "2. Trigonometry Calculation (sin, cos, tan, asin, acos, atan)\n";
        cout << "0. Exit\n";
        cout << "Enter choice: ";
        cin >> choice;

        if (choice == 0) {
            const char* exitMsg = "EXIT";
            send(sock, exitMsg, static_cast<int>(strlen(exitMsg)), 0);
            cout << "[CALC CLIENT] Exiting...\n";
            break;
        }

        ostringstream reqStream;
        if (choice == 1) {
            double a, b;
            char op;
            cout << "Enter expression (e.g., 25 * 4 or 10 + 5): ";
            cin >> a >> op >> b;
            reqStream << "ARITH " << a << " " << op << " " << b;
        } else if (choice == 2) {
            string func;
            double val;
            cout << "Enter function and angle/value (e.g., sin 30, cos 60, tan 45, asin 0.5): ";
            cin >> func >> val;
            reqStream << "TRIG " << func << " " << val;
        } else {
            cout << "Invalid choice!\n";
            continue;
        }

        string request = reqStream.str();
        send(sock, request.c_str(), static_cast<int>(request.length()), 0);
        cout << "[CALC CLIENT] Sent Request  : " << request << "\n";

        memset(buffer, 0, sizeof(buffer));
        int bytesRecv = recv(sock, buffer, sizeof(buffer) - 1, 0);
        if (bytesRecv > 0) {
            cout << "[CALC CLIENT] Server Reply  : " << buffer << "\n";
        } else {
            cout << "[CALC CLIENT] Server closed connection.\n";
            break;
        }
    }

    // 3. closesocket()
    closesocket(sock);
    WSACleanup();
    return 0;
}