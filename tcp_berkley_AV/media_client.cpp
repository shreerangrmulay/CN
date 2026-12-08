// Compile: g++ media_client.cpp -o media_client.exe -lws2_32
// Run:     .\media_client.exe 127.0.0.1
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
    char fileName[128];     // Filename
    long long fileSize;     // Exact size in bytes
};
#pragma pack(pop)

// Extracts only the filename from a full path
string extractBaseName(const string& path) {
    size_t pos = path.find_last_of("\\/");
    return (pos == string::npos) ? path : path.substr(pos + 1);
}

// Creates a valid playable 1-second 440Hz WAV file if user needs a sample audio file
void createSampleAudio(const string& filename) {
    ofstream f(filename, ios::binary);
    int sampleRate = 8000, numSamples = 8000;
    int dataSize = numSamples;
    int chunkSize = 36 + dataSize;
    short audioFormat = 1, numChannels = 1, blockAlign = 1, bitsPerSample = 8;

    f.write("RIFF", 4);
    f.write((char*)&chunkSize, 4);
    f.write("WAVEfmt ", 8);
    int subchunk1Size = 16;
    f.write((char*)&subchunk1Size, 4);
    f.write((char*)&audioFormat, 2);
    f.write((char*)&numChannels, 2);
    f.write((char*)&sampleRate, 4);
    f.write((char*)&sampleRate, 4);
    f.write((char*)&blockAlign, 2);
    f.write((char*)&bitsPerSample, 2);
    f.write("data", 4);
    f.write((char*)&dataSize, 4);

    for (int i = 0; i < numSamples; ++i) {
        unsigned char sample = (i % 18 < 9) ? 200 : 55; // Square tone
        f.write((char*)&sample, 1);
    }
    f.close();
}

// Creates a dummy binary MP4 container header + payload for testing if no video is present
void createSampleVideo(const string& filename) {
    ofstream f(filename, ios::binary);
    const char ftypBox[] = {
        0x00, 0x00, 0x00, 0x18, 'f', 't', 'y', 'p',
        'm', 'p', '4', '2', 0x00, 0x00, 0x00, 0x00,
        'm', 'p', '4', '2', 'i', 's', 'o', 'm'
    };
    f.write(ftypBox, sizeof(ftypBox));
    // Write 64 KB of binary payload to generate multiple TCP MSS segments in Wireshark
    char block[1024];
    for (int i = 0; i < 1024; ++i) block[i] = static_cast<char>(i & 0xFF);
    for (int k = 0; k < 64; ++k) f.write(block, sizeof(block));
    f.close();
}

bool sendMediaFile(SOCKET sock, const string& mediaTag, const string& filePath) {
    ifstream inFile(filePath, ios::binary | ios::ate);
    if (!inFile) {
        cout << "[MEDIA CLIENT] Error: Could not open \"" << filePath << "\".\n";
        return false;
    }

    long long fileSize = inFile.tellg();
    inFile.seekg(0, ios::beg);

    FileHeader header{};
    strncpy(header.mediaType, mediaTag.c_str(), sizeof(header.mediaType) - 1);
    string baseName = extractBaseName(filePath);
    strncpy(header.fileName, baseName.c_str(), sizeof(header.fileName) - 1);
    header.fileSize = fileSize;

    // 1. Send metadata header
    send(sock, (char*)&header, sizeof(header), 0);
    cout << "[MEDIA CLIENT] Sending [" << mediaTag << "] \"" << baseName
         << "\" (" << fileSize << " bytes)...\n";

    // 2. Stream binary file in 4 KB chunks
    const int CHUNK_SIZE = 4096;
    char buffer[CHUNK_SIZE];
    long long totalSent = 0;

    while (!inFile.eof()) {
        inFile.read(buffer, CHUNK_SIZE);
        streamsize bytesRead = inFile.gcount();
        if (bytesRead > 0) {
            int sent = send(sock, buffer, static_cast<int>(bytesRead), 0);
            if (sent == SOCKET_ERROR) {
                cout << "[MEDIA CLIENT] Send failed: " << WSAGetLastError() << "\n";
                inFile.close();
                return false;
            }
            totalSent += sent;
        }
    }
    inFile.close();
    cout << "[MEDIA CLIENT] Transmitted " << totalSent << " bytes.\n";

    // 3. Wait for Server confirmation
    char ackBuf[256] = {0};
    int n = recv(sock, ackBuf, sizeof(ackBuf) - 1, 0);
    if (n > 0) {
        cout << "[MEDIA CLIENT] Server Reply: " << ackBuf << "\n\n";
    }
    return true;
}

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
    servAddr.sin_port = htons(9092);
    servAddr.sin_addr.s_addr = inet_addr(serverIP);

    // 2. connect()
    if (connect(sock, (struct sockaddr*)&servAddr, sizeof(servAddr)) == SOCKET_ERROR) {
        cout << "Connect failed: " << WSAGetLastError() << "\n";
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    cout << "[MEDIA CLIENT] Connected to Server " << serverIP << ":9092\n";

    int choice;
    while (true) {
        cout << "\n--- Peer-to-Peer TCP Media Transfer ---\n";
        cout << "1. Transfer Audio File (Part a)\n";
        cout << "2. Transfer Video File (Part b)\n";
        cout << "3. Generate Sample Audio & Video Files (sample_audio.wav, sample_video.mp4)\n";
        cout << "0. Exit\n";
        cout << "Enter choice: ";
        cin >> choice;

        if (choice == 0) {
            FileHeader exitHdr{};
            strcpy(exitHdr.mediaType, "EXIT");
            send(sock, (char*)&exitHdr, sizeof(exitHdr), 0);
            cout << "[MEDIA CLIENT] Closing connection...\n";
            break;
        } else if (choice == 1) {
            string path;
            cout << "Enter audio filename/path (e.g., sample_audio.wav): ";
            cin >> path;
            sendMediaFile(sock, "AUDIO", path);
        } else if (choice == 2) {
            string path;
            cout << "Enter video filename/path (e.g., sample_video.mp4): ";
            cin >> path;
            sendMediaFile(sock, "VIDEO", path);
        } else if (choice == 3) {
            createSampleAudio("sample_audio.wav");
            createSampleVideo("sample_video.mp4");
            cout << "[MEDIA CLIENT] Created 'sample_audio.wav' and 'sample_video.mp4'.\n";
        } else {
            cout << "Invalid choice!\n";
        }
    }

    // 3. closesocket()
    closesocket(sock);
    WSACleanup();
    return 0;
}