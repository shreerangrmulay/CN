// Compile: g++ dns_lookup.cpp -o dns_lookup.exe -lws2_32
// Run:     .\dns_lookup.exe
#define _WIN32_WINNT 0x0501
#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
#include <cstring>
#include <winsock2.h>
#include <ws2tcpip.h>

using namespace std;

// Helper to strip http://, https://, port numbers, and paths from a URL
string cleanDomainInput(string input) {
    size_t protoPos = input.find("://");
    if (protoPos != string::npos) {
        input = input.substr(protoPos + 3);
    }
    size_t slashPos = input.find('/');
    if (slashPos != string::npos) {
        input = input.substr(0, slashPos);
    }
    size_t portPos = input.find(':');
    if (portPos != string::npos) {
        input = input.substr(0, portPos);
    }
    return input;
}

// 1. Forward DNS Lookup: URL / Domain -> IPv4 & IPv6 Addresses
void forwardLookup(const string& rawInput) {
    string hostname = cleanDomainInput(rawInput);

    addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_UNSPEC;      // IPv4 and IPv6
    hints.ai_socktype = SOCK_STREAM;  // Avoid duplicate protocol entries

    int status = getaddrinfo(hostname.c_str(), nullptr, &hints, &res);
    if (status != 0) {
        cout << "[DNS ERROR] Could not resolve \"" << hostname
             << "\" (WSA Error: " << WSAGetLastError() << ")\n";
        return;
    }

    cout << "\n--- Forward DNS Lookup Results ---\n";
    cout << "Queried Domain : " << hostname << "\n";

    vector<string> ipv4List, ipv6List;

    for (addrinfo* p = res; p != nullptr; p = p->ai_next) {
        char ipStr[NI_MAXHOST] = {0};

        // Universal replacement for inet_ntop (works on all MinGW versions)
        if (getnameinfo(p->ai_addr, static_cast<socklen_t>(p->ai_addrlen),
                        ipStr, sizeof(ipStr), nullptr, 0, NI_NUMERICHOST) == 0) {
            if (p->ai_family == AF_INET) {
                if (find(ipv4List.begin(), ipv4List.end(), ipStr) == ipv4List.end()) {
                    ipv4List.push_back(ipStr);
                }
            } else if (p->ai_family == AF_INET6) {
                if (find(ipv6List.begin(), ipv6List.end(), ipStr) == ipv6List.end()) {
                    ipv6List.push_back(ipStr);
                }
            }
        }
    }

    cout << "IPv4 Address(es) [A Record]   :\n";
    if (ipv4List.empty()) cout << "  None found\n";
    for (const string& ip : ipv4List) {
        cout << "  -> " << ip << "\n";
    }

    cout << "IPv6 Address(es) [AAAA Record]:\n";
    if (ipv6List.empty()) cout << "  None found\n";
    for (const string& ip : ipv6List) {
        cout << "  -> " << ip << "\n";
    }

    freeaddrinfo(res);
}

// 2. Reverse DNS Lookup: IP Address -> URL / Domain (PTR Record)
void reverseLookup(const string& ipInput) {
    addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_UNSPEC;
    hints.ai_flags = AI_NUMERICHOST;  // Parse raw IP without performing forward DNS

    // Universal replacement for inet_pton (supports both IPv4 and IPv6)
    if (getaddrinfo(ipInput.c_str(), nullptr, &hints, &res) != 0 || res == nullptr) {
        cout << "[DNS ERROR] Invalid IPv4 or IPv6 address format.\n";
        return;
    }

    char host[NI_MAXHOST] = {0};
    int status = getnameinfo(res->ai_addr, static_cast<socklen_t>(res->ai_addrlen),
                             host, sizeof(host), nullptr, 0, NI_NAMEREQD);

    cout << "\n--- Reverse DNS Lookup Results ---\n";
    cout << "Queried IP     : " << ipInput << "\n";
    if (status != 0) {
        cout << "Resolved Host  : No PTR (Reverse DNS) record found for this IP.\n";
    } else {
        cout << "Resolved Domain: " << host << "\n";
        cout << "URL Form       : https://" << host << "\n";
    }

    freeaddrinfo(res);
}

int main() {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        cout << "WSAStartup failed.\n";
        return 1;
    }

    int choice;
    string input;

    do {
        cout << "\n==============================\n";
        cout << "     DNS LOOKUP UTILITY       \n";
        cout << "==============================\n";
        cout << "1. URL / Domain -> IP Address (Forward DNS)\n";
        cout << "2. IP Address -> URL / Domain (Reverse DNS)\n";
        cout << "0. Exit\n";
        cout << "Enter choice: ";
        cin >> choice;

        if (choice == 1) {
            cout << "Enter URL or Domain (e.g., https://www.google.com or vit.edu): ";
            cin >> input;
            forwardLookup(input);
        } else if (choice == 2) {
            cout << "Enter IPv4 or IPv6 Address (e.g., 8.8.8.8 or 1.1.1.1): ";
            cin >> input;
            reverseLookup(input);
        } else if (choice == 0) {
            cout << "Exiting DNS Lookup Utility...\n";
        } else {
            cout << "Invalid choice! Try again.\n";
        }
    } while (choice != 0);

    WSACleanup();
    return 0;
}