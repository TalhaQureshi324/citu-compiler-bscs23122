#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <set>
#include <map>
#include <sstream>
#include <cstdlib>
using namespace std;

struct Quad {
    string op, a1, a2, res;
};

static vector<Quad> quads;
static vector<string> code;
static set<int> scalarSlots;
static set<int> tempSlots;

static void noteSlot(const string& x) {
    if (x.length() >= 2 && x[0] == 's' && x[1] >= '0' && x[1] <= '9') {
        scalarSlots.insert(atoi(x.c_str() + 1));
    }
    else if (x.length() >= 2 && x[0] == 't' && x[1] >= '0' && x[1] <= '9') {
        tempSlots.insert(atoi(x.c_str() + 1));
    }
}

static bool isComputeOp(const string& op) {
    return op == "ADD" || op == "SUB" || op == "MUL" || op == "DIV" || op == "NEG" || op == "NOT"
        || op == "EQ" || op == "NE" || op == "LT" || op == "LE" || op == "GT" || op == "GE";
}

static string pushOf(const string& x) {
    if (x.length() >= 2 && x[1] == 'c') return "PUSH_CHAR " + x.substr(2);
    if (x.length() >= 2 && x[1] == 'b') return "PUSH_BOOL " + x.substr(2);
    return "PUSH_INT " + x.substr(1);
}

static void emitOperand(vector<string>& out, const string& x) {
    if (x.length() >= 1 && x[0] == '#') {
        out.push_back(pushOf(x));
    }
    else {
        out.push_back("LOAD " + x);
        noteSlot(x);
    }
}

static void translate(const Quad& q) {
    vector<string> out;
    if (q.op == "TEMP") {
        noteSlot(q.res);
        return;
    }
    if (q.op == "DECL") {
        out.push_back("DECL " + q.res);
        noteSlot(q.res);
    }
    else if (q.op == "MOV") {
        emitOperand(out, q.a1);
        out.push_back("STORE " + q.res);
        noteSlot(q.res);
    }
    else if (isComputeOp(q.op)) {
        emitOperand(out, q.a1);
        if (q.op != "NEG" && q.op != "NOT") emitOperand(out, q.a2);
        out.push_back(q.op);
        out.push_back("STORE " + q.res);
        noteSlot(q.res);
    }
    else if (q.op == "JZ" || q.op == "JNZ") {
        emitOperand(out, q.a1);
        out.push_back(q.op + " " + q.res);
    }
    else if (q.op == "JMP") {
        out.push_back("JMP " + q.res);
    }
    else if (q.op == "LABEL") {
        out.push_back("LABEL " + q.res);
    }
    else if (q.op == "PRINT") {
        emitOperand(out, q.a1);
        out.push_back("PRINT");
    }
    else if (q.op == "HALT") {
        out.push_back("HALT");
    }
    for (int i = 0; i < (int)out.size(); i++) code.push_back(out[i]);
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cout << "usage: exegen <optimized.tac> [program.obj]" << endl;
        return 1;
    }
    ifstream input(argv[1]);
    if (!input) {
        cout << "Could not open input file: " << argv[1] << endl;
        return 1;
    }
    string line;
    bool header = true;
    while (getline(input, line)) {
        if (line == "") continue;
        stringstream ss(line);
        string f1, f2, f3, f4;
        if (!getline(ss, f1, '\t') || !getline(ss, f2, '\t') || !getline(ss, f3, '\t') || !getline(ss, f4, '\t')) {
            cout << "Invalid TAC line: " << line << endl;
            return 1;
        }
        if (header && f1 == "op") {
            header = false;
            continue;
        }
        header = false;
        Quad q;
        q.op = f1;
        q.a1 = f2;
        q.a2 = f3;
        q.res = f4;
        quads.push_back(q);
    }
    for (int i = 0; i < (int)quads.size(); i++) {
        translate(quads[i]);
    }
    string outPath = (argc >= 3) ? argv[2] : "program.obj";
    ofstream out(outPath.c_str());
    if (!out) {
        cout << "Could not create output file: " << outPath << endl;
        return 1;
    }
    out << "CITU-OBJ 1" << endl;
    for (set<int>::iterator it = scalarSlots.begin(); it != scalarSlots.end(); ++it) {
        out << "SLOT s" << *it << " scalar" << endl;
    }
    for (set<int>::iterator it = tempSlots.begin(); it != tempSlots.end(); ++it) {
        out << "SLOT t" << *it << " temp" << endl;
    }
    out << "CODE" << endl;
    for (int i = 0; i < (int)code.size(); i++) {
        out << code[i] << endl;
    }
    cout << "Executable generation completed: " << code.size() << " instructions, "
        << (scalarSlots.size() + tempSlots.size()) << " slots." << endl;
    cout << "Object file written to " << outPath << endl;
    return 0;
}
