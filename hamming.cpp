#include <iostream>
#include <string>
#include <vector>
#include <cmath>
#include <bitset>

using namespace std;

// Convert character to 7-bit or 8-bit binary string (MSB to LSB)
string charToBinary(char ch, int bitWidth) {
    string bin = "";
    for (int i = bitWidth - 1; i >= 0; --i) {
        bin += ((ch >> i) & 1) ? '1' : '0';
    }
    return bin;
}

// Convert 7-bit or 8-bit binary string back to character
char binaryToChar(const string& bin) {
    int val = 0;
    for (char bit : bin) {
        val = (val << 1) | (bit - '0');
    }
    return static_cast<char>(val);
}

// Generate Hamming Codeword (1-indexed from LSB, Even Parity)
vector<int> generateHammingCode(const string& dataBits) {
    int m = dataBits.length();
    int r = 0;
    while ((1 << r) < (m + r + 1)) {
        r++;
    }

    int totalLen = m + r;
    vector<int> codeword(totalLen + 1, 0); // 1-based indexing

    // Place data bits (dataBits[0] is MSB -> highest non-parity position)
    int dataIdx = 0;
    for (int pos = totalLen; pos >= 1; --pos) {
        if ((pos & (pos - 1)) != 0) { // Not a power of 2
            codeword[pos] = dataBits[dataIdx++] - '0';
        }
    }

    // Calculate even parity bits at positions 1, 2, 4, 8...
    for (int i = 0; i < r; ++i) {
        int parityPos = 1 << i;
        int parity = 0;
        for (int pos = 1; pos <= totalLen; ++pos) {
            if (pos & parityPos) {
                parity ^= codeword[pos];
            }
        }
        codeword[parityPos] = parity;
    }

    return codeword;
}

// Detect and correct single-bit error, then extract original data
string detectAndCorrect(vector<int>& received, int r, int& errorPos) {
    int totalLen = received.size() - 1;
    errorPos = 0;

    // Recompute syndrome bits
    for (int i = 0; i < r; ++i) {
        int parityPos = 1 << i;
        int parity = 0;
        for (int pos = 1; pos <= totalLen; ++pos) {
            if (pos & parityPos) {
                parity ^= received[pos];
            }
        }
        if (parity != 0) {
            errorPos += parityPos;
        }
    }

    // Correct bit if errorPos > 0
    if (errorPos > 0 && errorPos <= totalLen) {
        received[errorPos] ^= 1;
    }

    // Extract original data bits
    string extractedData = "";
    for (int pos = totalLen; pos >= 1; --pos) {
        if ((pos & (pos - 1)) != 0) {
            extractedData += (received[pos] ? '1' : '0');
        }
    }
    return extractedData;
}

void printCodeword(const vector<int>& cw) {
    for (int pos = cw.size() - 1; pos >= 1; --pos) {
        cout << cw[pos];
    }
    cout << "\n";
}

int main() {
    char ch;
    int bitWidth;

    cout << "Enter an ASCII character to transmit: ";
    cin >> ch;

    cout << "Select ASCII bit width (7 or 8): ";
    cin >> bitWidth;

    if (bitWidth != 7 && bitWidth != 8) {
        cout << "Invalid bit width! Choose 7 or 8.\n";
        return 1;
    }

    // 1. Sender Side
    string dataBits = charToBinary(ch, bitWidth);
    vector<int> codeword = generateHammingCode(dataBits);
    int totalLen = codeword.size() - 1;
    int r = totalLen - bitWidth;

    cout << "\n--- SENDER SIDE ---\n";
    cout << "Character          : '" << ch << "' (ASCII " << static_cast<int>(ch) << ")\n";
    cout << "Binary Data (" << bitWidth << "-bit): " << dataBits << "\n";
    cout << "Hamming Code (" << totalLen << "," << bitWidth << "): ";
    printCodeword(codeword);

    // 2. Channel Simulation (Optional Error Injection)
    int injectPos;
    cout << "\nEnter bit position to flip (1 to " << totalLen << ", or 0 for no error): ";
    cin >> injectPos;

    vector<int> received = codeword;
    if (injectPos >= 1 && injectPos <= totalLen) {
        received[injectPos] ^= 1;
        cout << "Injected 1-bit error at position " << injectPos << ".\n";
    } else {
        cout << "Transmitted without error.\n";
    }

    cout << "\n--- RECEIVER SIDE ---\n";
    cout << "Received Codeword  : ";
    printCodeword(received);

    // 3. Error Detection & Correction
    int detectedPos = 0;
    string recoveredBits = detectAndCorrect(received, r, detectedPos);

    if (detectedPos == 0) {
        cout << "Status             : No error detected.\n";
    } else {
        cout << "Status             : Error detected at bit position " << detectedPos << "!\n";
        cout << "Corrected Codeword : ";
        printCodeword(received);
    }

    char recoveredChar = binaryToChar(recoveredBits);
    cout << "Recovered Binary   : " << recoveredBits << "\n";
    cout << "Recovered Char     : '" << recoveredChar << "'\n";

    return 0;
}