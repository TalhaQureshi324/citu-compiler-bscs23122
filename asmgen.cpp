#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <sstream>
using namespace std;

struct Quad {
    string op, a1, a2, res;
};

static vector<Quad> quads;
static vector<string> text;
static set<string> slots;
static map<string, string> slotType;
static map<string, string> tempDefOp;
static map<string, string> tempSrc;
static map<string, string> tempType;
static int pbCount = 0;

static bool isSlotTok(const string& s) {
    return s.length() >= 2 && s[0] == 's' && s[1] >= '0' && s[1] <= '9';
}
static bool isTempTok(const string& s) {
    return s.length() >= 2 && s[0] == 't' && s[1] >= '0' && s[1] <= '9';
}
static bool isComputeOp(const string& op) {
    return op == "ADD" || op == "SUB" || op == "MUL" || op == "DIV" || op == "NEG" || op == "NOT"
        || op == "EQ" || op == "NE" || op == "LT" || op == "LE" || op == "GT" || op == "GE";
}

static void noteSlots(const Quad& q) {
    string ops[3] = { q.a1, q.a2, q.res };
    for (int k = 0; k < 3; k++) {
        if (isSlotTok(ops[k]) || isTempTok(ops[k])) slots.insert(ops[k]);
    }
}

static string literalType(const string& src) {
    if (src.length() >= 2 && src[0] == '#' && src[1] == 'c') return "char";
    if (src.length() >= 2 && src[0] == '#' && src[1] == 'b') return "bool";
    return "int";
}

static void analyze() {
    for (int i = 0; i < (int)quads.size(); i++) {
        Quad& q = quads[i];
        noteSlots(q);
        if (q.op == "MOV") {
            if (q.a1.length() >= 1 && q.a1[0] == '#') {
                string t = literalType(q.a1);
                if (isSlotTok(q.res)) slotType[q.res] = t;
                if (isTempTok(q.res)) { tempDefOp[q.res] = "MOV"; tempSrc[q.res] = q.a1; }
            }
            else if (isTempTok(q.res)) {
                tempDefOp[q.res] = "MOV";
                tempSrc[q.res] = q.a1;
            }
        }
        else if (isComputeOp(q.op) && isTempTok(q.res)) {
            tempDefOp[q.res] = q.op;
            tempSrc[q.res] = "";
            bool isBool = (q.op == "EQ" || q.op == "NE" || q.op == "LT" || q.op == "LE" || q.op == "GT" || q.op == "GE" || q.op == "NOT");
            tempType[q.res] = isBool ? "bool" : "int";
        }
    }
}

static string typeOf(const string& x, int depth) {
    if (x[0] == '#') return literalType(x);
    if (isTempTok(x)) {
        map<string, string>::iterator t = tempType.find(x);
        if (t != tempType.end()) return t->second;
        if (depth >= 8) return "int";
        map<string, string>::iterator d = tempDefOp.find(x);
        if (d == tempDefOp.end()) return "int";
        if (d->second == "MOV") {
            map<string, string>::iterator s = tempSrc.find(x);
            if (s != tempSrc.end() && (isSlotTok(s->second) || isTempTok(s->second))) {
                tempType[x] = "int";
                tempType[x] = typeOf(s->second, depth + 1);
                return tempType[x];
            }
            if (s != tempSrc.end() && s->second[0] == '#') return literalType(s->second);
            return "int";
        }
        return (d->second == "EQ" || d->second == "NE" || d->second == "LT" || d->second == "LE" || d->second == "GT" || d->second == "GE" || d->second == "NOT") ? "bool" : "int";
    }
    if (isSlotTok(x)) {
        map<string, string>::iterator t = slotType.find(x);
        return t != slotType.end() ? t->second : "int";
    }
    return "int";
}

static void emitLoad(const string& x, const string& reg) {
    if (x.length() >= 1 && x[0] == '#') {
        string v = x.substr(1);
        if (v.length() >= 1 && (v[0] == 'c' || v[0] == 'b')) v = v.substr(1);
        text.push_back("    mov " + reg + ", " + v);
    }
    else {
        text.push_back("    mov " + reg + ", [rel slot_" + x + "]");
    }
}

static void emitStore(const string& dst) {
    text.push_back("    mov [rel slot_" + dst + "], rax");
}

static void emitPrint(const string& x) {
    string ty = typeOf(x, 0);
    if (x[0] == '#') {
        if (ty == "char") text.push_back("    mov rax, " + x.substr(2));
        else if (ty == "bool") text.push_back("    mov rax, " + x.substr(2));
        else text.push_back("    mov rax, " + x.substr(1));
    }
    else {
        text.push_back("    mov rax, [rel slot_" + x + "]");
    }
    if (ty == "char") {
        text.push_back("    mov rdx, rax");
        text.push_back("    lea rcx, [rel fmt_char]");
        text.push_back("    xor eax, eax");
        text.push_back("    call printf");
    }
    else if (ty == "bool") {
        string tag = to_string(pbCount++);
        text.push_back("    test rax, rax");
        text.push_back("    jnz .pbT" + tag);
        text.push_back("    lea rdx, [rel str_false]");
        text.push_back("    jmp .pbD" + tag);
        text.push_back(".pbT" + tag + ":");
        text.push_back("    lea rdx, [rel str_true]");
        text.push_back(".pbD" + tag + ":");
        text.push_back("    lea rcx, [rel fmt_bool]");
        text.push_back("    xor eax, eax");
        text.push_back("    call printf");
    }
    else {
        text.push_back("    mov rdx, rax");
        text.push_back("    lea rcx, [rel fmt_int]");
        text.push_back("    xor eax, eax");
        text.push_back("    call printf");
    }
}

static void generate() {
    text.push_back("global main");
    text.push_back("extern printf");
    text.push_back("");
    text.push_back("SECTION .data");
    text.push_back("fmt_int:  db \"%lld\", 10, 0");
    text.push_back("fmt_char: db \"%c\", 10, 0");
    text.push_back("fmt_bool: db \"%s\", 10, 0");
    text.push_back("str_true: db \"true\", 0");
    text.push_back("str_false: db \"false\", 0");
    text.push_back("");
    text.push_back("SECTION .bss");
    for (set<string>::iterator it = slots.begin(); it != slots.end(); ++it) {
        text.push_back("slot_" + *it + ": resq 1");
    }
    text.push_back("");
    text.push_back("SECTION .text");
    text.push_back("main:");
    text.push_back("    push rbp");
    text.push_back("    mov rbp, rsp");
    text.push_back("    and rsp, -16");
    text.push_back("    sub rsp, 32");
    for (int i = 0; i < (int)quads.size(); i++) {
        Quad& q = quads[i];
        if (q.op == "TEMP" || q.op == "DECL") continue;
        if (q.op == "MOV") {
            emitLoad(q.a1, "rax");
            emitStore(q.res);
        }
        else if (q.op == "NEG" || q.op == "NOT") {
            emitLoad(q.a1, "rax");
            text.push_back(q.op == "NEG" ? "    neg rax" : "    xor rax, 1");
            emitStore(q.res);
        }
        else if (isComputeOp(q.op)) {
            emitLoad(q.a1, "rax");
            emitLoad(q.a2, "rbx");
            if (q.op == "DIV") {
                text.push_back("    cqo");
                text.push_back("    idiv rbx");
            }
            else {
                string m = "add";
                if (q.op == "SUB") m = "sub";
                else if (q.op == "MUL") m = "imul";
                else if (q.op == "EQ") m = "cmp";
                else if (q.op == "NE") m = "cmp";
                else if (q.op == "LT") m = "cmp";
                else if (q.op == "LE") m = "cmp";
                else if (q.op == "GT") m = "cmp";
                else if (q.op == "GE") m = "cmp";
                text.push_back("    " + m + " rax, rbx");
                if (q.op == "EQ") text.push_back("    sete al");
                else if (q.op == "NE") text.push_back("    setne al");
                else if (q.op == "LT") text.push_back("    setl al");
                else if (q.op == "LE") text.push_back("    setle al");
                else if (q.op == "GT") text.push_back("    setg al");
                else if (q.op == "GE") text.push_back("    setge al");
                if (q.op == "EQ" || q.op == "NE" || q.op == "LT" || q.op == "LE" || q.op == "GT" || q.op == "GE") {
                    text.push_back("    movzx rax, al");
                }
            }
            emitStore(q.res);
        }
        else if (q.op == "LABEL") {
            text.push_back(q.res + ":");
        }
        else if (q.op == "JMP") {
            text.push_back("    jmp " + q.res);
        }
        else if (q.op == "JZ" || q.op == "JNZ") {
            emitLoad(q.a1, "rax");
            text.push_back("    test rax, rax");
            if (q.op == "JZ") text.push_back("    jz " + q.res);
            else text.push_back("    jnz " + q.res);
        }
        else if (q.op == "PRINT") {
            emitPrint(q.a1);
        }
        else if (q.op == "HALT") {
            text.push_back("    mov eax, 0");
            text.push_back("    mov rsp, rbp");
            text.push_back("    pop rbp");
            text.push_back("    ret");
        }
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cout << "usage: asmgen <optimized.tac> [program.asm]" << endl;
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
    analyze();
    generate();
    string outPath = (argc >= 3) ? argv[2] : "program.asm";
    ofstream out(outPath.c_str());
    if (!out) {
        cout << "Could not create output file: " << outPath << endl;
        return 1;
    }
    out << "; Citu x86-64 assembly (NASM) - generated from " << argv[1] << endl;
    for (int i = 0; i < (int)text.size(); i++) {
        out << text[i] << endl;
    }
    cout << "Assembly generation completed: " << text.size() << " lines, " << slots.size() << " slots." << endl;
    cout << "Assembly written to " << outPath << endl;
    return 0;
}
