#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <sstream>
#include <cstdlib>
using namespace std;

struct SlotDef {
    string name, type;
};
struct Inst {
    string op, arg;
};

static vector<SlotDef> slotTable;
static vector<Inst> code;

static bool isSlotName(const string& s) {
    return s.length() >= 2 && (s[0] == 's' || s[0] == 't') && s[1] >= '0' && s[1] <= '9';
}
static bool isLabelName(const string& s) {
    return s.length() >= 2 && s[0] == 'L' && s[1] >= '0' && s[1] <= '9';
}

static bool parseSlotNum(const string& name, int& out) {
    if (!isSlotName(name)) return false;
    out = atoi(name.c_str() + 1);
    return true;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cout << "usage: linker <program.obj> [program.bc]" << endl;
        return 1;
    }
    ifstream input(argv[1]);
    if (!input) {
        cout << "Could not open input file: " << argv[1] << endl;
        return 1;
    }
    string line;
    bool inCode = false;
    while (getline(input, line)) {
        if (line == "") continue;
        if (line == "CODE") {
            inCode = true;
            continue;
        }
        if (!inCode) {
            stringstream ss(line);
            string tag, name, type;
            if (!(ss >> tag)) continue;
            if (tag == "CITU-OBJ") continue;
            if (tag == "SLOT") {
                if (!(ss >> name >> type)) {
                    cout << "Link error: malformed SLOT record '" << line << "'" << endl;
                    return 1;
                }
                SlotDef sd;
                sd.name = name;
                sd.type = type;
                slotTable.push_back(sd);
            }
            continue;
        }
        stringstream ss(line);
        string op, arg;
        ss >> op;
        ss >> arg;
        Inst inst;
        inst.op = op;
        inst.arg = arg;
        code.push_back(inst);
    }
    set<string> declared;
    for (int i = 0; i < (int)slotTable.size(); i++) {
        if (declared.count(slotTable[i].name)) {
            cout << "Link error: duplicate slot declaration '" << slotTable[i].name << "'" << endl;
            return 1;
        }
        declared.insert(slotTable[i].name);
    }
    set<string> used;
    for (int i = 0; i < (int)code.size(); i++) {
        if ((code[i].op == "DECL" || code[i].op == "LOAD" || code[i].op == "STORE")) {
            if (!isSlotName(code[i].arg)) {
                cout << "Link error: instruction '" << code[i].op << "' has invalid slot operand '" << code[i].arg << "'" << endl;
                return 1;
            }
            used.insert(code[i].arg);
        }
    }
    vector<SlotDef> usedScalars, usedTemps;
    for (int i = 0; i < (int)slotTable.size(); i++) {
        if (used.find(slotTable[i].name) == used.end()) continue;
        if (slotTable[i].type == "scalar") usedScalars.push_back(slotTable[i]);
        else if (slotTable[i].type == "temp") usedTemps.push_back(slotTable[i]);
        else {
            cout << "Link error: unknown slot type '" << slotTable[i].type << "'" << endl;
            return 1;
        }
    }
    for (int i = 0; i < (int)usedScalars.size(); i++) {
        for (int j = i + 1; j < (int)usedScalars.size(); j++) {
            int a, b;
            parseSlotNum(usedScalars[i].name, a);
            parseSlotNum(usedScalars[j].name, b);
            if (b < a) {
                SlotDef t = usedScalars[i];
                usedScalars[i] = usedScalars[j];
                usedScalars[j] = t;
            }
        }
    }
    for (int i = 0; i < (int)usedTemps.size(); i++) {
        for (int j = i + 1; j < (int)usedTemps.size(); j++) {
            int a, b;
            parseSlotNum(usedTemps[i].name, a);
            parseSlotNum(usedTemps[j].name, b);
            if (b < a) {
                SlotDef t = usedTemps[i];
                usedTemps[i] = usedTemps[j];
                usedTemps[j] = t;
            }
        }
    }
    map<string, int> slotIndex;
    int next = 0;
    for (int i = 0; i < (int)usedScalars.size(); i++) slotIndex[usedScalars[i].name] = next++;
    for (int i = 0; i < (int)usedTemps.size(); i++) slotIndex[usedTemps[i].name] = next++;
    int slotCount = next;
    map<string, int> labelIndex;
    int instrCount = 0;
    for (int i = 0; i < (int)code.size(); i++) {
        if (code[i].op == "LABEL") {
            if (labelIndex.count(code[i].arg)) {
                cout << "Link error: duplicate label '" << code[i].arg << "'" << endl;
                return 1;
            }
            labelIndex[code[i].arg] = instrCount;
        }
        else {
            instrCount++;
        }
    }
    vector<string> finalCode;
    bool linkError = false;
    for (int i = 0; i < (int)code.size(); i++) {
        string op = code[i].op;
        string arg = code[i].arg;
        if (op == "LABEL") continue;
        if (op == "DECL" || op == "LOAD" || op == "STORE") {
            if (!declared.count(arg)) {
                cout << "Link error: undeclared slot '" << arg << "' referenced by '" << op << "'" << endl;
                linkError = true;
                continue;
            }
            finalCode.push_back(op + " " + to_string(slotIndex[arg]));
        }
        else if (op == "JZ" || op == "JNZ" || op == "JMP") {
            map<string, int>::iterator li = labelIndex.find(arg);
            if (li == labelIndex.end()) {
                cout << "Link error: undefined label '" << arg << "' referenced by '" << op << "'" << endl;
                linkError = true;
                continue;
            }
            finalCode.push_back(op + " " + to_string(li->second));
        }
        else {
            finalCode.push_back(op + (arg != "" ? " " + arg : ""));
        }
    }
    if (linkError) {
        cout << "Linking failed." << endl;
        return 1;
    }
    string outPath = (argc >= 3) ? argv[2] : "program.bc";
    ofstream out(outPath.c_str());
    if (!out) {
        cout << "Could not create output file: " << outPath << endl;
        return 1;
    }
    out << "CITU-BC 1" << endl;
    for (int i = 0; i < (int)usedScalars.size(); i++) {
        out << "SLOT " << slotIndex[usedScalars[i].name] << " " << usedScalars[i].type << endl;
    }
    for (int i = 0; i < (int)usedTemps.size(); i++) {
        out << "SLOT " << slotIndex[usedTemps[i].name] << " " << usedTemps[i].type << endl;
    }
    for (int i = 0; i < (int)finalCode.size(); i++) {
        out << finalCode[i] << endl;
    }
    cout << "Linking completed: " << slotCount << " slots, " << finalCode.size() << " instructions." << endl;
    cout << "Executable written to " << outPath << endl;
    return 0;
}
