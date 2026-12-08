#include <iostream>
#include <string>
#include <vector>

using namespace std;

// Helper to display signal levels and an ASCII waveform
void printWaveform(const string& title, const vector<int>& levels, int samplesPerBit) {
    cout << "\n=== " << title << " ===\n";
    cout << "Signal Levels: ";
    for (size_t i = 0; i < levels.size(); ++i) {
        if (levels[i] > 0) cout << "+V ";
        else if (levels[i] < 0) cout << "-V ";
        else cout << " 0 ";
        if ((i + 1) % samplesPerBit == 0) cout << "| ";
    }
    cout << "\n\nWaveform:\n";

    // +V rail
    cout << "+V | ";
    for (size_t i = 0; i < levels.size(); ++i) {
        cout << (levels[i] == 1 ? "---" : "   ");
        if ((i + 1) % samplesPerBit == 0) cout << " ";
    }
    cout << "\n";

    // 0V rail
    cout << " 0 | ";
    for (size_t i = 0; i < levels.size(); ++i) {
        cout << (levels[i] == 0 ? "---" : "   ");
        if ((i + 1) % samplesPerBit == 0) cout << " ";
    }
    cout << "\n";

    // -V rail
    cout << "-V | ";
    for (size_t i = 0; i < levels.size(); ++i) {
        cout << (levels[i] == -1 ? "---" : "   ");
        if ((i + 1) % samplesPerBit == 0) cout << " ";
    }
    cout << "\n";
}

// 1. Unipolar NRZ: 1 -> +V, 0 -> 0
void unipolarNRZ(const string& bits) {
    vector<int> levels;
    for (char b : bits) {
        levels.push_back(b == '1' ? 1 : 0);
    }
    printWaveform("Unipolar NRZ", levels, 1);
}

// 2. Polar NRZ-L: 0 -> +V, 1 -> -V (Forouzan convention)
void polarNRZ_L(const string& bits) {
    vector<int> levels;
    for (char b : bits) {
        levels.push_back(b == '0' ? 1 : -1);
    }
    printWaveform("Polar NRZ-L", levels, 1);
}

// 3. Polar NRZ-I: 0 -> No inversion, 1 -> Invert level at start of bit
void polarNRZ_I(const string& bits) {
    vector<int> levels;
    int currentLevel = 1; // Assume initial state is +V
    for (char b : bits) {
        if (b == '1') {
            currentLevel = -currentLevel;
        }
        levels.push_back(currentLevel);
    }
    printWaveform("Polar NRZ-I (Initial = +V)", levels, 1);
}

// 4. Bipolar AMI: 0 -> 0V, 1 -> Alternates between +V and -V
void bipolarAMI(const string& bits) {
    vector<int> levels;
    int lastOnePolarity = -1; // First '1' will become +V
    for (char b : bits) {
        if (b == '0') {
            levels.push_back(0);
        } else {
            lastOnePolarity = -lastOnePolarity;
            levels.push_back(lastOnePolarity);
        }
    }
    printWaveform("Bipolar AMI", levels, 1);
}

// 5. Polar Manchester (Forouzan convention):
//    0 -> High-to-Low (+V to -V)
//    1 -> Low-to-High (-V to +V)
void manchester(const string& bits) {
    vector<int> levels;
    for (char b : bits) {
        if (b == '0') {
            levels.push_back(1);
            levels.push_back(-1);
        } else {
            levels.push_back(-1);
            levels.push_back(1);
        }
    }
    printWaveform("Manchester Encoding", levels, 2);
}

// 6. Differential Manchester (Forouzan convention):
//    Always transitions at mid-bit.
//    0 -> Transition at start of bit
//    1 -> No transition at start of bit
void differentialManchester(const string& bits) {
    vector<int> levels;
    int currentLevel = 1; // Assume previous bit ended at +V
    for (char b : bits) {
        if (b == '0') {
            currentLevel = -currentLevel; // Transition at start
        }
        // First half of bit
        levels.push_back(currentLevel);
        // Mandatory mid-bit transition for second half
        currentLevel = -currentLevel;
        levels.push_back(currentLevel);
    }
    printWaveform("Differential Manchester (Initial = +V)", levels, 2);
}

int main() {
    string bits;
    cout << "Enter binary bit stream (e.g., 01001110): ";
    cin >> bits;

    for (char b : bits) {
        if (b != '0' && b != '1') {
            cout << "Invalid input! Please enter only 0s and 1s.\n";
            return 1;
        }
    }

    int choice;
    do {
        cout << "\n--- Line Coding Schemes ---\n";
        cout << "1. Unipolar NRZ\n";
        cout << "2. Polar NRZ (NRZ-L)\n";
        cout << "3. Polar NRZ Inverted (NRZ-I)\n";
        cout << "4. Bipolar Encoding (AMI)\n";
        cout << "5. Manchester Encoding\n";
        cout << "6. Differential Manchester Encoding\n";
        cout << "7. Run All Schemes\n";
        cout << "0. Exit\n";
        cout << "Enter choice: ";
        cin >> choice;

        switch (choice) {
            case 1: unipolarNRZ(bits); break;
            case 2: polarNRZ_L(bits); break;
            case 3: polarNRZ_I(bits); break;
            case 4: bipolarAMI(bits); break;
            case 5: manchester(bits); break;
            case 6: differentialManchester(bits); break;
            case 7:
                unipolarNRZ(bits);
                polarNRZ_L(bits);
                polarNRZ_I(bits);
                bipolarAMI(bits);
                manchester(bits);
                differentialManchester(bits);
                break;
            case 0: cout << "Exiting...\n"; break;
            default: cout << "Invalid choice!\n";
        }
    } while (choice != 0);

    return 0;
}