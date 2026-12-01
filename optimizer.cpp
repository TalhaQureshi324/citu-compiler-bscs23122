#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <climits>
#include <sstream>
using namespace std;

struct Quad {
    string op, a1, a2, res;
};

static vector<Quad> quads;

static bool isArith(const string& op) {
    return op == "ADD" || op == "SUB" || op == "MUL" || op == "DIV";
}
static bool isJump(const string& op) {
    return op == "JMP" || op == "JZ" || op == "JNZ";
}
static bool endsBlock(const string& op) {
    return isJump(op) || op == "HALT";
}

static bool parseIntLiteral(const string& s, long long& v) {
    if (s.length() < 2 || s[0] != '#') return false;
    if (s[1] == 'c' || s[1] == 'b') return false;
    for (int i = 1; i < (int)s.length(); i++) {
        if (s[i] < '0' || s[i] > '9') return false;
    }
    try {
        v = stoll(s.substr(1));
    }
    catch (...) {
        return false;
    }
    return true;
}

static bool isTemp(const string& s) {
    return s.length() >= 2 && s[0] == 't' && s[1] >= '0' && s[1] <= '9';
}
static bool isSymbol(const string& s) {
    return s.length() >= 2 && s[0] == 's' && s[1] >= '0' && s[1] <= '9';
}

static void computeBlocks(vector<int>& blockOf) {
    blockOf.assign(quads.size(), 0);
    int cur = 0;
    for (int i = 0; i < (int)quads.size(); i++) {
        if (i == 0 || quads[i].op == "LABEL" || (i > 0 && endsBlock(quads[i - 1].op))) cur++;
        blockOf[i] = cur;
    }
}

static string substOperand(const string& x, map<string, long long>& consts, map<string, string>& copies) {
    map<string, long long>::iterator c = consts.find(x);
    if (c != consts.end()) return "#" + to_string(c->second);
    map<string, string>::iterator k = copies.find(x);
    if (k != copies.end()) return k->second;
    return x;
}

static void foldAndPropagate() {
    vector<int> blockOf;
    computeBlocks(blockOf);
    int total = (int)quads.size();
    for (int start = 0; start < total;) {
        int end = start;
        while (end < total && blockOf[end] == blockOf[start]) end++;
        map<string, long long> consts;
        map<string, string> copies;
        for (int i = start; i < end; i++) {
            Quad& q = quads[i];
            if (q.op == "TEMP" || q.op == "LABEL") continue;
            q.a1 = substOperand(q.a1, consts, copies);
            q.a2 = substOperand(q.a2, consts, copies);
            if (isArith(q.op) || q.op == "NEG") {
                bool folded = false;
                if (q.op == "NEG") {
                    long long a;
                    if (parseIntLiteral(q.a1, a) && a != LLONG_MIN) {
                        q.op = "MOV";
                        q.a1 = "#" + to_string(-a);
                        q.a2 = "-";
                        folded = true;
                    }
                }
                else {
                    long long a, b;
                    if (parseIntLiteral(q.a1, a) && parseIntLiteral(q.a2, b)) {
                        long long r = 0;
                        bool ov = false, trap = false;
                        if (q.op == "ADD") ov = __builtin_add_overflow(a, b, &r);
                        else if (q.op == "SUB") ov = __builtin_sub_overflow(a, b, &r);
                        else if (q.op == "MUL") ov = __builtin_mul_overflow(a, b, &r);
                        else {
                            if (b == 0 || (a == LLONG_MIN && b == -1)) trap = true;
                            else r = a / b;
                        }
                        if (!ov && !trap) {
                            q.op = "MOV";
                            q.a1 = "#" + to_string(r);
                            q.a2 = "-";
                            folded = true;
                        }
                    }
                }
                if (folded && isTemp(q.res)) consts[q.res] = stoll(q.a1.substr(1));
                else if (folded && isSymbol(q.res)) consts[q.res] = stoll(q.a1.substr(1));
                else {
                    consts.erase(q.res);
                    copies.erase(q.res);
                }
                continue;
            }
            if (q.op == "MOV") {
                long long v;
                if (parseIntLiteral(q.a1, v)) {
                    consts[q.res] = v;
                    copies.erase(q.res);
                }
                else if (q.a1[0] == 's' || q.a1[0] == 't') {
                    consts.erase(q.res);
                    copies[q.res] = q.a1;
                }
                else {
                    consts.erase(q.res);
                    copies.erase(q.res);
                }
                continue;
            }
            if (q.op == "DECL") {
                consts.erase(q.res);
                copies.erase(q.res);
                continue;
            }
            consts.erase(q.res);
            copies.erase(q.res);
        }
        start = end;
    }
}

static void removeDeadTemps() {
    map<string, int> uses;
    for (int i = 0; i < (int)quads.size(); i++) {
        if (quads[i].op == "TEMP") continue;
        if (isTemp(quads[i].a1)) uses[quads[i].a1]++;
        if (isTemp(quads[i].a2)) uses[quads[i].a2]++;
    }
    map<string, int> defIdx, tempIdx;
    for (int i = 0; i < (int)quads.size(); i++) {
        if (isTemp(quads[i].res) && quads[i].op != "TEMP") defIdx[quads[i].res] = i;
        if (quads[i].op == "TEMP") tempIdx[quads[i].res] = i;
    }
    set<int> remove;
    for (map<string, int>::iterator it = defIdx.begin(); it != defIdx.end(); ++it) {
        map<string, int>::iterator u = uses.find(it->first);
        if (u == uses.end() || u->second == 0) {
            if (quads[it->second].op == "MOV") {
                remove.insert(it->second);
                map<string, int>::iterator t = tempIdx.find(it->first);
                if (t != tempIdx.end()) remove.insert(t->second);
            }
        }
    }
    if (remove.empty()) return;
    vector<Quad> next;
    for (int i = 0; i < (int)quads.size(); i++) {
        if (remove.find(i) == remove.end()) next.push_back(quads[i]);
    }
    quads = next;
}

static bool removeUnreachable() {
    vector<Quad> next;
    bool changed = false;
    bool skipping = false;
    for (int i = 0; i < (int)quads.size(); i++) {
        if (!skipping) {
            next.push_back(quads[i]);
            if (quads[i].op == "JMP" || quads[i].op == "HALT") skipping = true;
        }
        else {
            if (quads[i].op == "LABEL") {
                next.push_back(quads[i]);
                skipping = false;
            }
            else {
                changed = true;
            }
        }
    }
    quads = next;
    return changed;
}

static bool threadJumps() {
    map<string, int> labelPos;
    for (int i = 0; i < (int)quads.size(); i++) {
        if (quads[i].op == "LABEL") labelPos[quads[i].res] = i;
    }
    bool changed = false;
    for (int i = 0; i < (int)quads.size(); i++) {
        if (!isJump(quads[i].op)) continue;
        string dst = quads[i].res;
        set<string> visited;
        while (true) {
            map<string, int>::iterator p = labelPos.find(dst);
            if (p == labelPos.end()) break;
            int li = p->second;
            if (li + 1 >= (int)quads.size() || quads[li + 1].op != "JMP") break;
            string nx = quads[li + 1].res;
            if (nx == dst || visited.count(nx) || visited.count(dst)) break;
            visited.insert(dst);
            dst = nx;
            changed = true;
        }
        quads[i].res = dst;
    }
    return changed;
}

static bool removeRedundantJumps() {
    set<int> remove;
    for (int i = 0; i + 1 < (int)quads.size(); i++) {
        if (quads[i].op == "JMP" && quads[i + 1].op == "LABEL" && quads[i].res == quads[i + 1].res) {
            remove.insert(i);
        }
    }
    if (remove.empty()) return false;
    vector<Quad> next;
    for (int i = 0; i < (int)quads.size(); i++) {
        if (remove.find(i) == remove.end()) next.push_back(quads[i]);
    }
    quads = next;
    return true;
}

static bool cleanupLabels() {
    bool changed = false;
    map<string, string> merge;
    for (int i = 0; i + 1 < (int)quads.size(); i++) {
        if (quads[i].op == "LABEL" && quads[i + 1].op == "LABEL") {
            merge[quads[i].res] = quads[i + 1].res;
        }
    }
    if (!merge.empty()) {
        for (int i = 0; i < (int)quads.size(); i++) {
            if (isJump(quads[i].op)) {
                map<string, string>::iterator m = merge.find(quads[i].res);
                if (m != merge.end()) {
                    quads[i].res = m->second;
                    changed = true;
                }
            }
        }
        vector<Quad> next;
        for (int i = 0; i < (int)quads.size(); i++) {
            bool drop = (quads[i].op == "LABEL") && (merge.find(quads[i].res) != merge.end()) && (i + 1 < (int)quads.size()) && (quads[i + 1].op == "LABEL");
            if (!drop) next.push_back(quads[i]);
            else changed = true;
        }
        quads = next;
    }
    map<string, int> refs;
    for (int i = 0; i < (int)quads.size(); i++) {
        if (isJump(quads[i].op)) refs[quads[i].res]++;
    }
    vector<Quad> next;
    for (int i = 0; i < (int)quads.size(); i++) {
        if (quads[i].op == "LABEL" && refs.find(quads[i].res) == refs.end()) {
            changed = true;
            continue;
        }
        next.push_back(quads[i]);
    }
    quads = next;
    return changed;
}

static void optimize() {
    for (int iter = 0; iter < 10; iter++) {
        int before = (int)quads.size();
        foldAndPropagate();
        removeDeadTemps();
        bool c1 = removeUnreachable();
        bool c2 = threadJumps();
        bool c3 = removeRedundantJumps();
        bool c4 = cleanupLabels();
        if ((int)quads.size() == before && !c1 && !c2 && !c3 && !c4) break;
    }
}

static string pad(const string& s, int w) {
    string r = s + ' ';
    while ((int)r.length() < w) r += ' ';
    return r;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cout << "usage: optimizer <ir.tsv> [optimized.tac]" << endl;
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
    int before = (int)quads.size();
    optimize();
    int after = (int)quads.size();
    cout << "op       arg1     arg2     result" << endl;
    for (int i = 0; i < after; i++) {
        cout << pad(quads[i].op, 8) << pad(quads[i].a1, 9) << pad(quads[i].a2, 9) << quads[i].res << endl;
    }
    cout << endl;
    cout << "Optimization completed: " << before << " -> " << after << " quadruples." << endl;
    string outPath = (argc >= 3) ? argv[2] : "optimized.tac";
    ofstream out(outPath.c_str());
    if (!out) {
        cout << "Could not create output file: " << outPath << endl;
        return 1;
    }
    out << "op\targ1\targ2\tresult" << endl;
    for (int i = 0; i < after; i++) {
        out << quads[i].op << "\t" << quads[i].a1 << "\t" << quads[i].a2 << "\t" << quads[i].res << endl;
    }
    cout << "Optimized TAC written to " << outPath << endl;
    return 0;
}
