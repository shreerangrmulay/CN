#include <iostream>
#include <string>

using namespace std;

// Convert character to 7-bit or 8-bit binary string (MSB to LSB)
string charToBinary(char ch, int bitWidth) {
    string bin = "";
    for (int i = bitWidth - 1; i >= 0; --i) {
        bin += ((ch >> i) & 1) ? '1' : '0';
    }
    return bin;
}

// Convert binary string back to character
char binaryToChar(const string& bin) {
    int val = 0;
    for (char bit : bin) {
        val = (val << 1) | (bit - '0');
    }
    return static_cast<char>(val);
}

// Modulo-2 Binary Division (XOR) to compute CRC remainder
string computeCRC(const string& input, const string& generator) {
    int genLen = generator.length();
    string temp = input;

    for (size_t i = 0; i <= temp.length() - genLen; ++i) {
        if (temp[i] == '1') {
            for (int j = 0; j < genLen; ++j) {
                temp[i + j] = (temp[i + j] == generator[j]) ? '0' : '1';
            }
        }
    }

    // Remainder is the last (genLen - 1) bits
    return temp.substr(temp.length() - (genLen - 1));
}

int main() {
    char ch;
    int bitWidth;
    string generator;

    cout << "Enter an ASCII character to transmit: ";
    cin >> ch;

    cout << "Select ASCII bit width (7 or 8): ";
    cin >> bitWidth;

    if (bitWidth != 7 && bitWidth != 8) {
        cout << "Invalid bit width! Choose 7 or 8.\n";
        return 1;
    }

    // Example generator polynomials:
    // CRC-4 (x^4 + x + 1) -> 10011
    // CRC-8 (x^8 + x^2 + x + 1) -> 100000111
    cout << "Enter Generator Polynomial in binary (e.g., 10011 for CRC-4): ";
    cin >> generator;

    for (char b : generator) {
        if (b != '0' && b != '1') {
            cout << "Invalid generator! Use binary digits (0 and 1) only.\n";
            return 1;
        }
    }
    if (generator.length() < 2 || generator[0] != '1') {
        cout << "Generator must start with '1' and have length >= 2.\n";
        return 1;
    }

    // 1. Sender Side
    string dataBits = charToBinary(ch, bitWidth);
    int r = generator.length() - 1;
    string paddedData = dataBits + string(r, '0');
    string crcRemainder = computeCRC(paddedData, generator);
    string transmittedFrame = dataBits + crcRemainder;

    cout << "\n--- SENDER SIDE ---\n";
    cout << "Character          : '" << ch << "' (ASCII " << static_cast<int>(ch) << ")\n";
    cout << "Binary Data (" << bitWidth << "-bit): " << dataBits << "\n";
    cout << "Generator (Divisor): " << generator << "\n";
    cout << "Padded Dataword    : " << paddedData << "\n";
    cout << "CRC Remainder      : " << crcRemainder << "\n";
    cout << "Transmitted Frame  : " << transmittedFrame << "\n";

    // 2. Channel Simulation (Optional Error Injection)
    int totalLen = transmittedFrame.length();
    int injectPos;
    cout << "\nEnter bit position to flip (1 to " << totalLen << " from left, or 0 for no error): ";
    cin >> injectPos;

    string receivedFrame = transmittedFrame;
    if (injectPos >= 1 && injectPos <= totalLen) {
        receivedFrame[injectPos - 1] = (receivedFrame[injectPos - 1] == '0') ? '1' : '0';
        cout << "Injected error at bit position " << injectPos << ".\n";
    } else {
        cout << "Transmitted without error.\n";
    }

    // 3. Receiver Side
    cout << "\n--- RECEIVER SIDE ---\n";
    cout << "Received Frame     : " << receivedFrame << "\n";

    string syndrome = computeCRC(receivedFrame, generator);
    cout << "Receiver Remainder : " << syndrome << "\n";

    bool hasError = (syndrome.find('1') != string::npos);
    if (hasError) {
        cout << "Status             : ERROR DETECTED! Remainder is non-zero. Frame discarded.\n";
    } else {
        string extractedData = receivedFrame.substr(0, bitWidth);
        char recoveredChar = binaryToChar(extractedData);
        cout << "Status             : NO ERROR (Zero remainder). Frame accepted.\n";
        cout << "Recovered Binary   : " << extractedData << "\n";
        cout << "Recovered Char     : '" << recoveredChar << "'\n";
    }

    return 0;
}