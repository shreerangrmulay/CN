// Compile: g++ udp_file_sender.cpp -o udp_file_sender.exe -lws2_32
// Run:     .\udp_file_sender.exe 127.0.0.1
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

string getBaseName(const string& path) {
    size_t pos = path.find_last_of("\\/");
    return (pos == string::npos) ? path : path.substr(pos + 1);
}

// Reliable UDP packet send with Stop-and-Wait ACK & timeout retransmission
bool sendPacketWithAck(SOCKET sockfd, sockaddr_in& servAddr, UdpPacket& pkt) {
    UdpPacket ack{};
    int servLen = sizeof(servAddr);
    int retries = 0;

    while (retries < 5) {
        sendto(sockfd, (char*)&pkt, sizeof(pkt), 0,
               (struct sockaddr*)&servAddr, servLen);

        int n = recvfrom(sockfd, (char*)&ack, sizeof(ack), 0,
                         (struct sockaddr*)&servAddr, &servLen);
        if (n > 0 && ack.type == 3 && ack.seq == pkt.seq) {
            return true;
        }
        retries++;
        cout << "[UDP SENDER] Timeout on Seq " << pkt.seq << ", retry " << retries << "...\n";
    }
    return false;
}

bool transferFileUDP(SOCKET sockfd, sockaddr_in& servAddr,
                     const string& category, const string& filePath) {
    ifstream inFile(filePath.c_str(), ios::binary);
    if (!inFile) {
        cout << "[UDP SENDER] Error: Cannot open \"" << filePath << "\".\n";
        return false;
    }

    string baseName = getBaseName(filePath);

    // 1. Send START_META datagram
    UdpPacket startPkt{};
    startPkt.type = 0;
    startPkt.seq = 0;
    strncpy(startPkt.category, category.c_str(), sizeof(startPkt.category) - 1);
    strncpy(startPkt.fileName, baseName.c_str(), sizeof(startPkt.fileName) - 1);

    if (!sendPacketWithAck(sockfd, servAddr, startPkt)) {
        cout << "[UDP SENDER] Receiver unreachable.\n";
        return false;
    }

    cout << "[UDP SENDER] Sending [" << category << "] \"" << baseName << "\" via UDP...\n";

    // 2. Send binary file in 1024-byte UDP datagrams
    int seq = 0;
    long long totalSent = 0;

    while (!inFile.eof()) {
        UdpPacket dataPkt{};
        dataPkt.type = 1;
        dataPkt.seq = seq;
        strncpy(dataPkt.category, category.c_str(), sizeof(dataPkt.category) - 1);
        strncpy(dataPkt.fileName, baseName.c_str(), sizeof(dataPkt.fileName) - 1);

        inFile.read(dataPkt.data, CHUNK_SIZE);
        int bytesRead = static_cast<int>(inFile.gcount());
        if (bytesRead <= 0) break;

        dataPkt.dataLen = bytesRead;
        if (!sendPacketWithAck(sockfd, servAddr, dataPkt)) {
            cout << "[UDP SENDER] Transfer aborted due to packet loss.\n";
            inFile.close();
            return false;
        }

        totalSent += bytesRead;
        seq++;
    }
    inFile.close();

    // 3. Send END_FILE datagram
    UdpPacket endPkt{};
    endPkt.type = 2;
    endPkt.seq = seq;
    strncpy(endPkt.category, category.c_str(), sizeof(endPkt.category) - 1);
    strncpy(endPkt.fileName, baseName.c_str(), sizeof(endPkt.fileName) - 1);
    sendPacketWithAck(sockfd, servAddr, endPkt);

    cout << "[UDP SENDER] Completed [" << category << "] \"" << baseName
         << "\" (" << totalSent << " bytes in " << seq << " UDP packets).\n\n";
    return true;
}

// Helper to generate all 4 test file types (Script, Text, Audio, Video)
void generateSampleFiles() {
    // 1. Script file (.py)
    {
        ofstream f("sample_script.py");
        f << "#!/usr/bin/env python3\n"
          << "def greet(peer):\n"
          << "    print(f'Hello {peer}, transferred over UDP Berkeley Sockets!')\n\n"
          << "if __name__ == '__main__':\n"
          << "    greet('Peer B')\n";
    }
    // 2. Text file (.txt)
    {
        ofstream f("sample_text.txt");
        f << "Computer Networks Laboratory - UDP File Transfer Assignment\n"
          << "Protocol: User Datagram Protocol (SOCK_DGRAM) on Port 9095\n"
          << "Modes Tested: Wired Ethernet and Wireless IEEE 802.11 Peer-to-Peer.\n";
    }
    // 3. Valid 440Hz WAV Audio file (.wav)
    {
        ofstream f("sample_audio.wav", ios::binary);
        int sampleRate = 8000, numSamples = 8000, dataSize = 8000, chunkSize = 36 + dataSize;
        short audioFormat = 1, numChannels = 1, blockAlign = 1, bitsPerSample = 8;
        int subchunk1Size = 16;
        f.write("RIFF", 4); f.write((char*)&chunkSize, 4); f.write("WAVEfmt ", 8);
        f.write((char*)&subchunk1Size, 4); f.write((char*)&audioFormat, 2);
        f.write((char*)&numChannels, 2); f.write((char*)&sampleRate, 4);
        f.write((char*)&sampleRate, 4); f.write((char*)&blockAlign, 2);
        f.write((char*)&bitsPerSample, 2); f.write("data", 4); f.write((char*)&dataSize, 4);
        for (int i = 0; i < numSamples; ++i) {
            unsigned char sample = (i % 18 < 9) ? 200 : 55;
            f.write((char*)&sample, 1);
        }
    }
    // 4. Sample MP4 Video file (.mp4 - 16 KB binary payload)
    {
        ofstream f("sample_video.mp4", ios::binary);
        const char ftypBox[] = {
            0x00, 0x00, 0x00, 0x18, 'f', 't', 'y', 'p',
            'm', 'p', '4', '2', 0x00, 0x00, 0x00, 0x00,
            'm', 'p', '4', '2', 'i', 's', 'o', 'm'
        };
        f.write(ftypBox, sizeof(ftypBox));
        char block[1024];
        for (int i = 0; i < 1024; ++i) block[i] = static_cast<char>(i & 0xFF);
        for (int k = 0; k < 16; ++k) f.write(block, sizeof(block));
    }
    cout << "[UDP SENDER] Generated: sample_script.py, sample_text.txt, sample_audio.wav, sample_video.mp4\n";
}

int main(int argc, char* argv[]) {
    const char* destIP = (argc > 1) ? argv[1] : "127.0.0.1";

    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        cout << "WSAStartup failed.\n";
        return 1;
    }

    // 1. socket() - Create UDP datagram socket
    SOCKET sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd == INVALID_SOCKET) {
        cout << "Socket creation failed: " << WSAGetLastError() << "\n";
        WSACleanup();
        return 1;
    }

    // 1000 ms timeout for Stop-and-Wait ACK
    DWORD timeout = 1000;
    setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));

    sockaddr_in servAddr{};
    servAddr.sin_family = AF_INET;
    servAddr.sin_port = htons(9095);
    servAddr.sin_addr.s_addr = inet_addr(destIP);

    cout << "[UDP SENDER] Ready to transfer files to " << destIP << ":9095\n";

    int choice;
    string path;
    while (true) {
        cout << "\n--- Peer-to-Peer UDP Multi-File Transfer ---\n";
        cout << "1. Send Script File (e.g., sample_script.py)\n";
        cout << "2. Send Text File   (e.g., sample_text.txt)\n";
        cout << "3. Send Audio File  (e.g., sample_audio.wav)\n";
        cout << "4. Send Video File  (e.g., sample_video.mp4)\n";
        cout << "5. Generate All 4 Sample Files Automatically\n";
        cout << "6. Transfer All 4 Sample Files Sequentially\n";
        cout << "0. Exit\n";
        cout << "Enter choice: ";
        cin >> choice;

        if (choice == 0) {
            UdpPacket exitPkt{};
            exitPkt.type = 4;
            sendto(sockfd, (char*)&exitPkt, sizeof(exitPkt), 0,
                   (struct sockaddr*)&servAddr, sizeof(servAddr));
            cout << "[UDP SENDER] Exiting...\n";
            break;
        } else if (choice == 1) {
            cout << "Enter Script file path: "; cin >> path;
            transferFileUDP(sockfd, servAddr, "SCRIPT", path);
        } else if (choice == 2) {
            cout << "Enter Text file path: "; cin >> path;
            transferFileUDP(sockfd, servAddr, "TEXT", path);
        } else if (choice == 3) {
            cout << "Enter Audio file path: "; cin >> path;
            transferFileUDP(sockfd, servAddr, "AUDIO", path);
        } else if (choice == 4) {
            cout << "Enter Video file path: "; cin >> path;
            transferFileUDP(sockfd, servAddr, "VIDEO", path);
        } else if (choice == 5) {
            generateSampleFiles();
        } else if (choice == 6) {
            generateSampleFiles();
            transferFileUDP(sockfd, servAddr, "SCRIPT", "sample_script.py");
            transferFileUDP(sockfd, servAddr, "TEXT",   "sample_text.txt");
            transferFileUDP(sockfd, servAddr, "AUDIO",  "sample_audio.wav");
            transferFileUDP(sockfd, servAddr, "VIDEO",  "sample_video.mp4");
        } else {
            cout << "Invalid choice!\n";
        }
    }

    closesocket(sockfd);
    WSACleanup();
    return 0;
}