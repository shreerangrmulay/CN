// Compile: g++ packet_analyzer.cpp -o packet_analyzer.exe
// Run:     .\packet_analyzer.exe capture.pcap
#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <iomanip>
#include <cstdint>

using namespace std;

// Endianness conversion helpers (Network Byte Order -> Host Byte Order)
uint16_t readU16BE(const uint8_t* p) {
    return (static_cast<uint16_t>(p[0]) << 8) | static_cast<uint16_t>(p[1]);
}

uint32_t readU32BE(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8)  |
           static_cast<uint32_t>(p[3]);
}

// Global PCAP File Header (24 bytes)
#pragma pack(push, 1)
struct PcapGlobalHeader {
    uint32_t magic_number;   // 0xa1b2c3d4 (microseconds) or 0xa1b23c4d (nanoseconds)
    uint16_t version_major;
    uint16_t version_minor;
    int32_t  thiszone;
    uint32_t sigfigs;
    uint32_t snaplen;
    uint32_t network;        // 1 = LINKTYPE_ETHERNET
};

// Per-Packet PCAP Record Header (16 bytes)
struct PcapPacketHeader {
    uint32_t ts_sec;
    uint32_t ts_usec;
    uint32_t incl_len;       // Number of bytes saved in file
    uint32_t orig_len;       // Actual length on wire
};
#pragma pack(pop)

string formatMAC(const uint8_t* mac) {
    ostringstream oss;
    oss << hex << setfill('0');
    for (int i = 0; i < 6; ++i) {
        oss << setw(2) << static_cast<int>(mac[i]);
        if (i < 5) oss << ":";
    }
    return oss.str();
}

string formatIPv4(const uint8_t* ip) {
    ostringstream oss;
    oss << static_cast<int>(ip[0]) << "."
        << static_cast<int>(ip[1]) << "."
        << static_cast<int>(ip[2]) << "."
        << static_cast<int>(ip[3]);
    return oss.str();
}

string decodeTcpFlags(uint8_t flags) {
    string res = "";
    if (flags & 0x01) res += "FIN ";
    if (flags & 0x02) res += "SYN ";
    if (flags & 0x04) res += "RST ";
    if (flags & 0x08) res += "PSH ";
    if (flags & 0x10) res += "ACK ";
    if (flags & 0x20) res += "URG ";
    if (res.empty()) res = "NONE";
    return res;
}

void analyzePacket(int pktNum, const vector<uint8_t>& frame, uint32_t origLen,
                   int& ethCount, int& ipCount, int& tcpCount, int& udpCount) {
    cout << "====================================================================\n";
    cout << "PACKET #" << pktNum << " | Captured Length: " << frame.size()
         << " bytes | Wire Length: " << origLen << " bytes\n";
    cout << "====================================================================\n";

    // ---------------------------------------------------------
    // 1. ETHERNET II HEADER (14 Bytes)
    // ---------------------------------------------------------
    if (frame.size() < 14) {
        cout << "[!] Truncated Ethernet frame.\n\n";
        return;
    }
    ethCount++;

    string dstMAC = formatMAC(&frame[0]);
    string srcMAC = formatMAC(&frame[6]);
    uint16_t etherType = readU16BE(&frame[12]);

    cout << "[1] ETHERNET II HEADER (14 Bytes)\n";
    cout << "    Destination MAC : " << dstMAC << "\n";
    cout << "    Source MAC      : " << srcMAC << "\n";
    cout << "    EtherType       : 0x" << hex << setw(4) << setfill('0') << etherType << dec;
    if (etherType == 0x0800) cout << " (IPv4)\n";
    else if (etherType == 0x0806) cout << " (ARP)\n";
    else if (etherType == 0x86DD) cout << " (IPv6)\n";
    else cout << " (Other)\n";

    // Stop if payload is not IPv4
    if (etherType != 0x0800) {
        cout << "\n";
        return;
    }

    // ---------------------------------------------------------
    // 2. IPv4 HEADER (Minimum 20 Bytes, starts at offset 14)
    // ---------------------------------------------------------
    const size_t ipOffset = 14;
    if (frame.size() < ipOffset + 20) {
        cout << "[!] Truncated IPv4 header.\n\n";
        return;
    }
    ipCount++;

    uint8_t verIhl = frame[ipOffset];
    uint8_t version = (verIhl >> 4) & 0x0F;
    uint8_t ihl = verIhl & 0x0F;
    size_t ipHeaderLen = ihl * 4;

    uint8_t tos = frame[ipOffset + 1];
    uint16_t totalLen = readU16BE(&frame[ipOffset + 2]);
    uint16_t id = readU16BE(&frame[ipOffset + 4]);
    uint16_t flagsFrag = readU16BE(&frame[ipOffset + 6]);
    uint8_t ipFlags = (flagsFrag >> 13) & 0x07;
    uint16_t fragOffset = flagsFrag & 0x1FFF;
    uint8_t ttl = frame[ipOffset + 8];
    uint8_t protocol = frame[ipOffset + 9];
    uint16_t ipChecksum = readU16BE(&frame[ipOffset + 10]);
    string srcIP = formatIPv4(&frame[ipOffset + 12]);
    string dstIP = formatIPv4(&frame[ipOffset + 16]);

    cout << "[2] IPv4 HEADER (" << ipHeaderLen << " Bytes)\n";
    cout << "    Version         : " << static_cast<int>(version)
         << " | Header Length (IHL): " << ipHeaderLen << " bytes\n";
    cout << "    DSCP/ECN (TOS)  : 0x" << hex << setw(2) << setfill('0') << static_cast<int>(tos) << dec
         << " | Total Length: " << totalLen << " bytes\n";
    cout << "    Identification  : 0x" << hex << setw(4) << setfill('0') << id << dec
         << " | Flags: 0x" << hex << static_cast<int>(ipFlags) << dec
         << " | Fragment Offset: " << fragOffset << "\n";
    cout << "    Time To Live    : " << static_cast<int>(ttl)
         << " | Protocol: " << static_cast<int>(protocol);
    if (protocol == 6) cout << " (TCP)";
    else if (protocol == 17) cout << " (UDP)";
    else if (protocol == 1) cout << " (ICMP)";
    cout << " | Checksum: 0x" << hex << setw(4) << setfill('0') << ipChecksum << dec << "\n";
    cout << "    Source IP       : " << srcIP << "\n";
    cout << "    Destination IP  : " << dstIP << "\n";

    size_t l4Offset = ipOffset + ipHeaderLen;

    // ---------------------------------------------------------
    // 3. TCP HEADER (Minimum 20 Bytes, Protocol == 6)
    // ---------------------------------------------------------
    if (protocol == 6) {
        if (frame.size() < l4Offset + 20) {
            cout << "[!] Truncated TCP header.\n\n";
            return;
        }
        tcpCount++;

        uint16_t srcPort = readU16BE(&frame[l4Offset]);
        uint16_t dstPort = readU16BE(&frame[l4Offset + 2]);
        uint32_t seqNum  = readU32BE(&frame[l4Offset + 4]);
        uint32_t ackNum  = readU32BE(&frame[l4Offset + 8]);
        uint8_t dataOff  = (frame[l4Offset + 12] >> 4) & 0x0F;
        size_t tcpHdrLen = dataOff * 4;
        uint8_t tcpFlags = frame[l4Offset + 13];
        uint16_t winSize = readU16BE(&frame[l4Offset + 14]);
        uint16_t tcpCsum = readU16BE(&frame[l4Offset + 16]);
        uint16_t urgPtr  = readU16BE(&frame[l4Offset + 18]);

        int payloadBytes = static_cast<int>(totalLen) - static_cast<int>(ipHeaderLen + tcpHdrLen);
        if (payloadBytes < 0) payloadBytes = 0;

        cout << "[3] TCP HEADER (" << tcpHdrLen << " Bytes)\n";
        cout << "    Source Port     : " << srcPort
             << " | Destination Port: " << dstPort << "\n";
        cout << "    Sequence Number : " << seqNum << "\n";
        cout << "    Ack Number      : " << ackNum << "\n";
        cout << "    Header Length   : " << tcpHdrLen << " bytes"
             << " | Flags: 0x" << hex << setw(2) << setfill('0') << static_cast<int>(tcpFlags) << dec
             << " [" << decodeTcpFlags(tcpFlags) << "]\n";
        cout << "    Window Size     : " << winSize
             << " | Checksum: 0x" << hex << setw(4) << setfill('0') << tcpCsum << dec
             << " | Urgent Ptr: " << urgPtr << "\n";
        cout << "    TCP Payload     : " << payloadBytes << " bytes\n";
    }
    // ---------------------------------------------------------
    // 4. UDP HEADER (Fixed 8 Bytes, Protocol == 17)
    // ---------------------------------------------------------
    else if (protocol == 17) {
        if (frame.size() < l4Offset + 8) {
            cout << "[!] Truncated UDP header.\n\n";
            return;
        }
        udpCount++;

        uint16_t srcPort = readU16BE(&frame[l4Offset]);
        uint16_t dstPort = readU16BE(&frame[l4Offset + 2]);
        uint16_t udpLen  = readU16BE(&frame[l4Offset + 4]);
        uint16_t udpCsum = readU16BE(&frame[l4Offset + 6]);
        int payloadBytes = (udpLen >= 8) ? (udpLen - 8) : 0;

        cout << "[4] UDP HEADER (8 Bytes)\n";
        cout << "    Source Port     : " << srcPort
             << " | Destination Port: " << dstPort << "\n";
        cout << "    UDP Length      : " << udpLen << " bytes (8B Header + "
             << payloadBytes << "B Payload)\n";
        cout << "    UDP Checksum    : 0x" << hex << setw(4) << setfill('0') << udpCsum << dec << "\n";
    }

    cout << "\n";
}

int main(int argc, char* argv[]) {
    string filename;
    if (argc > 1) {
        filename = argv[1];
    } else {
        cout << "Enter Wireshark capture filename (.pcap): ";
        cin >> filename;
    }

    ifstream file(filename.c_str(), ios::binary);
    if (!file) {
        cout << "[ERROR] Could not open file: " << filename << "\n";
        return 1;
    }

    PcapGlobalHeader globalHdr{};
    file.read(reinterpret_cast<char*>(&globalHdr), sizeof(globalHdr));
    if (!file || (globalHdr.magic_number != 0xa1b2c3d4 && globalHdr.magic_number != 0xa1b23c4d)) {
        cout << "[ERROR] Invalid or unsupported capture file!\n"
             << "Note: Save your Wireshark capture as 'Wireshark/tcpdump/... - pcap (*.pcap)' (not .pcapng).\n";
        return 1;
    }

    if (globalHdr.network != 1) {
        cout << "[WARNING] Link-layer type is " << globalHdr.network
             << " (Expected 1 = Wired Ethernet).\n";
    }

    cout << "Analyzing Wired Ethernet PCAP File: " << filename << "\n";
    cout << "PCAP Version: " << globalHdr.version_major << "." << globalHdr.version_minor
         << " | SnapLen: " << globalHdr.snaplen << " bytes\n\n";

    int pktNum = 0, ethCount = 0, ipCount = 0, tcpCount = 0, udpCount = 0;

    while (true) {
        PcapPacketHeader pktHdr{};
        file.read(reinterpret_cast<char*>(&pktHdr), sizeof(pktHdr));
        if (!file || file.gcount() < static_cast<streamsize>(sizeof(pktHdr))) {
            break; // Reached EOF
        }

        vector<uint8_t> packetData(pktHdr.incl_len);
        file.read(reinterpret_cast<char*>(packetData.data()), pktHdr.incl_len);
        if (!file) break;

        pktNum++;
        analyzePacket(pktNum, packetData, pktHdr.orig_len, ethCount, ipCount, tcpCount, udpCount);
    }

    cout << "==================== PROTOCOL SUMMARY ====================\n";
    cout << "Total Frames Analyzed : " << pktNum << "\n";
    cout << "Ethernet II Frames    : " << ethCount << "\n";
    cout << "IPv4 Packets          : " << ipCount << "\n";
    cout << "TCP Segments          : " << tcpCount << "\n";
    cout << "UDP Datagrams         : " << udpCount << "\n";
    cout << "==========================================================\n";

    file.close();
    return 0;
}