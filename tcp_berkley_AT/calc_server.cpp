// Compile: g++ calc_server.cpp -o calc_server.exe -lws2_32
// Run:     .\calc_server.exe
#include <iostream>
#include <sstream>
#include <string>
#include <cmath>
#include <cstring>
#include <winsock2.h>
#include <ws2tcpip.h>

using namespace std;

const double PI = 3.14159265358979323846;

string evaluateRequest(const string& req) {
    stringstream ss(req);
    string mode;
    ss >> mode;

    // Part (a): Arithmetic Calculator
    if (mode == "ARITH") {
        double a, b;
        char op;
        if (!(ss >> a >> op >> b)) {
            return "ERROR: Invalid arithmetic format. Expected: ARITH <num1> <op> <num2>";
        }

        double res = 0.0;
        switch (op) {
            case '+': res = a + b; break;
            case '-': res = a - b; break;
            case '*': res = a * b; break;
            case '/':
                if (b == 0) return "ERROR: Division by zero!";
                res = a / b;
                break;
            case '%':
                if (static_cast<long long>(b) == 0) return "ERROR: Modulo by zero!";
                res = static_cast<long long>(a) % static_cast<long long>(b);
                break;
            case '^': res = pow(a, b); break;
            default:  return "ERROR: Unsupported operator (use +, -, *, /, %, ^)";
        }
        ostringstream out;
        out << "Result (" << a << " " << op << " " << b << ") = " << res;
        return out.str();
    }

    // Part (b): Trigonometry Calculator (Input angle in degrees)
    if (mode == "TRIG") {
        string func;
        double val;
        if (!(ss >> func >> val)) {
            return "ERROR: Invalid trig format. Expected: TRIG <func> <value>";
        }

        double rad = val * PI / 180.0;
        double res = 0.0;
        ostringstream out;

        if (func == "sin") {
            res = sin(rad);
            out << "sin(" << val << " deg) = " << res;
        } else if (func == "cos") {
            res = cos(rad);
            out << "cos(" << val << " deg) = " << res;
        } else if (func == "tan") {
            if (fabs(cos(rad)) < 1e-12) return "ERROR: tan(" + to_string(val) + " deg) is undefined!";
            res = tan(rad);
            out << "tan(" << val << " deg) = " << res;
        } else if (func == "asin") {
            if (val < -1.0 || val > 1.0) return "ERROR: asin domain is [-1, 1]";
            res = asin(val) * 180.0 / PI;
            out << "asin(" << val << ") = " << res << " deg";
        } else if (func == "acos") {
            if (val < -1.0 || val > 1.0) return "ERROR: acos domain is [-1, 1]";
            res = acos(val) * 180.0 / PI;
            out << "acos(" << val << ") = " << res << " deg";
        } else if (func == "atan") {
            res = atan(val) * 180.0 / PI;
            out << "atan(" << val << ") = " << res << " deg";
        } else {
            return "ERROR: Unsupported trig function (use sin, cos, tan, asin, acos, atan)";
        }
        return out.str();
    }

    return "ERROR: Unknown command.";
}

int main() {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        cout << "WSAStartup failed.\n";
        return 1;
    }

    // 1. socket()
    SOCKET serverSock = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSock == INVALID_SOCKET) {
        cout << "Socket creation failed: " << WSAGetLastError() << "\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in servAddr{}, cliAddr{};
    servAddr.sin_family = AF_INET;
    servAddr.sin_addr.s_addr = INADDR_ANY;
    servAddr.sin_port = htons(9091);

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

    cout << "[CALC SERVER] Listening on TCP port 9091 (Arithmetic & Trigonometry)...\n";

    // 4. accept()
    int cliLen = sizeof(cliAddr);
    SOCKET clientSock = accept(serverSock, (struct sockaddr*)&cliAddr, &cliLen);
    if (clientSock == INVALID_SOCKET) {
        cout << "Accept failed: " << WSAGetLastError() << "\n";
        closesocket(serverSock);
        WSACleanup();
        return 1;
    }

    cout << "[CALC SERVER] Connected to Peer: " << inet_ntoa(cliAddr.sin_addr) << "\n\n";

    char buffer[1024];
    while (true) {
        memset(buffer, 0, sizeof(buffer));
        int bytesRecv = recv(clientSock, buffer, sizeof(buffer) - 1, 0);
        if (bytesRecv <= 0) break;

        string request(buffer);
        if (request == "EXIT") {
            cout << "[CALC SERVER] Client disconnected. Closing session.\n";
            break;
        }

        cout << "[CALC SERVER] Request from Peer : " << request << "\n";
        string response = evaluateRequest(request);
        cout << "[CALC SERVER] Sending Response  : " << response << "\n\n";

        send(clientSock, response.c_str(), static_cast<int>(response.length()), 0);
    }

    // 5. closesocket()
    closesocket(clientSock);
    closesocket(serverSock);
    WSACleanup();
    return 0;
}