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

static bool isValueDef(const Quad& q) {
    return q.op != "TEMP" && q.op != "LABEL" && !isJump(q.op) && q.op != "HALT";
}

static map<string, vector<int> > collectDefs() {
    map<string, vector<int> > defsOf;
    for (int i = 0; i < (int)quads.size(); i++) {
        if (isValueDef(quads[i])) defsOf[quads[i].res].push_back(i);
    }
    return defsOf;
}

static void reachingDefs(const vector<int>& blockOf, const map<string, vector<int> >& defsOf, vector<set<int> >& blockIn) {
    int maxB = 0;
    for (int i = 0; i < (int)blockOf.size(); i++) {
        if (blockOf[i] > maxB) maxB = blockOf[i];
    }
    vector<vector<int> > insns(maxB + 1);
    for (int i = 0; i < (int)blockOf.size(); i++) {
        insns[blockOf[i]].push_back(i);
    }
    map<string, int> labelBlock;
    for (int i = 0; i < (int)quads.size(); i++) {
        if (quads[i].op == "LABEL") labelBlock[quads[i].res] = blockOf[i];
    }
    vector<set<int> > gen(maxB + 1);
    vector<map<string, int> > exposed(maxB + 1);
    vector<vector<int> > succ(maxB + 1);
    for (int b = 1; b <= maxB; b++) {
        for (int i = 0; i < (int)insns[b].size(); i++) {
            int idx = insns[b][i];
            if (isValueDef(quads[idx])) exposed[b][quads[idx].res] = idx;
        }
        for (map<string, int>::iterator it = exposed[b].begin(); it != exposed[b].end(); ++it) {
            gen[b].insert(it->second);
        }
        Quad last = quads[insns[b].back()];
        if (last.op == "JMP") {
            map<string, int>::iterator lb = labelBlock.find(last.res);
            if (lb != labelBlock.end()) succ[b].push_back(lb->second);
        }
        else if (last.op == "JZ" || last.op == "JNZ") {
            map<string, int>::iterator lb = labelBlock.find(last.res);
            if (lb != labelBlock.end()) succ[b].push_back(lb->second);
            if (b + 1 <= maxB) succ[b].push_back(b + 1);
        }
        else if (last.op != "HALT") {
            if (b + 1 <= maxB) succ[b].push_back(b + 1);
        }
    }
    vector<set<int> > IN(maxB + 1), OUT(maxB + 1);
    vector<set<int> > kill(maxB + 1);
    vector<vector<int> > pred(maxB + 1);
    for (int b = 1; b <= maxB; b++) {
        set<string> targets;
        for (map<string, int>::iterator it = exposed[b].begin(); it != exposed[b].end(); ++it) {
            targets.insert(it->first);
        }
        for (set<string>::iterator td = targets.begin(); td != targets.end(); ++td) {
            map<string, vector<int> >::const_iterator dl = defsOf.find(*td);
            if (dl == defsOf.end()) continue;
            for (int j = 0; j < (int)dl->second.size(); j++) {
                if (gen[b].find(dl->second[j]) == gen[b].end()) kill[b].insert(dl->second[j]);
            }
        }
        for (int s = 0; s < (int)succ[b].size(); s++) {
            pred[succ[b][s]].push_back(b);
        }
    }
    vector<int> work;
    vector<bool> onWork(maxB + 1, true);
    for (int b = 1; b <= maxB; b++) work.push_back(b);
    int head = 0;
    while (head < (int)work.size()) {
        int b = work[head];
        head++;
        onWork[b] = false;
        set<int> in;
        for (int p = 0; p < (int)pred[b].size(); p++) {
            for (set<int>::iterator it = OUT[pred[b][p]].begin(); it != OUT[pred[b][p]].end(); ++it) {
                in.insert(*it);
            }
        }
        IN[b] = in;
        set<int> out = gen[b];
        for (set<int>::iterator it = in.begin(); it != in.end(); ++it) {
            if (kill[b].find(*it) == kill[b].end()) out.insert(*it);
        }
        if (out != OUT[b]) {
            OUT[b] = out;
            for (int s = 0; s < (int)succ[b].size(); s++) {
                int t = succ[b][s];
                if (!onWork[t]) {
                    work.push_back(t);
                    onWork[t] = true;
                }
            }
        }
    }
    blockIn = IN;
}

static string globalSubst(const string& x, map<string, set<int> >& cur, int depth) {
    string v = x;
    while (depth < 8) {
        if (!(isTemp(v) || isSymbol(v))) break;
        map<string, set<int> >::iterator it = cur.find(v);
        if (it == cur.end() || (int)it->second.size() != 1) break;
        int d = *(it->second.begin());
        if (quads[d].op != "MOV") break;
        string src = quads[d].a1;
        if (src == v) break;
        if (src[0] != '#' && src[0] != 's' && src[0] != 't') break;
        v = src;
        depth++;
    }
    return v;
}

static void globalPropagate(const vector<int>& blockOf, const vector<set<int> >& blockIn) {
    int maxB = 0;
    for (int i = 0; i < (int)blockOf.size(); i++) {
        if (blockOf[i] > maxB) maxB = blockOf[i];
    }
    vector<vector<int> > insns(maxB + 1);
    for (int i = 0; i < (int)blockOf.size(); i++) {
        insns[blockOf[i]].push_back(i);
    }
    for (int b = 1; b <= maxB; b++) {
        map<string, set<int> > cur;
        for (set<int>::iterator it = blockIn[b].begin(); it != blockIn[b].end(); ++it) {
            cur[quads[*it].res].insert(*it);
        }
        for (int i = 0; i < (int)insns[b].size(); i++) {
            int idx = insns[b][i];
            Quad& q = quads[idx];
            if (q.op == "TEMP" || q.op == "LABEL") continue;
            q.a1 = globalSubst(q.a1, cur, 0);
            q.a2 = globalSubst(q.a2, cur, 0);
            if (isValueDef(q)) {
                cur[q.res].clear();
                cur[q.res].insert(idx);
            }
        }
    }
}

static bool algebraicSimplify() {
    bool changed = false;
    for (int i = 0; i < (int)quads.size(); i++) {
        Quad& q = quads[i];
        string op = q.op;
        if (op == "ADD" || op == "SUB" || op == "MUL" || op == "DIV") {
            long long a, b;
            bool aLit = parseIntLiteral(q.a1, a);
            bool bLit = parseIntLiteral(q.a2, b);
            if ((op == "ADD" || op == "SUB") && bLit && b == 0) {
                q.op = "MOV";
                q.a2 = "-";
                changed = true;
                continue;
            }
            if (op == "ADD" && aLit && a == 0) {
                q.op = "MOV";
                q.a1 = q.a2;
                q.a2 = "-";
                changed = true;
                continue;
            }
            if ((op == "MUL" || op == "DIV") && bLit && b == 1) {
                q.op = "MOV";
                q.a2 = "-";
                changed = true;
                continue;
            }
            if (op == "MUL" && aLit && a == 1) {
                q.op = "MOV";
                q.a1 = q.a2;
                q.a2 = "-";
                changed = true;
                continue;
            }
            if (op == "MUL" && ((aLit && a == 0) || (bLit && b == 0))) {
                q.op = "MOV";
                q.a1 = "#0";
                q.a2 = "-";
                changed = true;
                continue;
            }
            if (op == "SUB" && aLit && a == 0 && !bLit) {
                q.op = "NEG";
                q.a1 = q.a2;
                q.a2 = "-";
                changed = true;
                continue;
            }
            if (op == "SUB" && !aLit && !bLit && q.a1 == q.a2) {
                q.op = "MOV";
                q.a1 = "#0";
                q.a2 = "-";
                changed = true;
                continue;
            }
        }
        else if (op == "EQ" || op == "NE" || op == "LT" || op == "LE" || op == "GT" || op == "GE") {
            if (q.a1 == q.a2) {
                bool isTrue = (op == "EQ" || op == "LE" || op == "GE");
                q.op = "MOV";
                q.a1 = isTrue ? "#b1" : "#b0";
                q.a2 = "-";
                changed = true;
            }
        }
    }
    return changed;
}

static bool foldConstantJumps() {
    bool changed = false;
    vector<Quad> next;
    for (int i = 0; i < (int)quads.size(); i++) {
        Quad& q = quads[i];
        if ((q.op == "JZ" || q.op == "JNZ") && (q.a1 == "#b0" || q.a1 == "#b1")) {
            bool cond = (q.a1 == "#b1");
            bool taken = (q.op == "JNZ") ? cond : !cond;
            changed = true;
            if (taken) {
                q.op = "JMP";
                q.a1 = "-";
                next.push_back(q);
            }
            continue;
        }
        next.push_back(q);
    }
    quads = next;
    return changed;
}

static bool isComputeOp(const string& op) {
    return op == "ADD" || op == "SUB" || op == "MUL" || op == "DIV" || op == "NEG" || op == "NOT"
        || op == "EQ" || op == "NE" || op == "LT" || op == "LE" || op == "GT" || op == "GE";
}

static string makeCseKey(string op, string a1, string a2) {
    if ((op == "ADD" || op == "MUL" || op == "EQ" || op == "NE") && a2 < a1) {
        string t = a1;
        a1 = a2;
        a2 = t;
    }
    else if (op == "LT" && a2 < a1) op = "GT";
    else if (op == "GT" && a2 < a1) op = "LT";
    else if (op == "LE" && a2 < a1) op = "GE";
    else if (op == "GE" && a2 < a1) op = "LE";
    return "\x01" + op + "\x01" + a1 + "\x01" + a2 + "\x01";
}

static bool cseLocal() {
    vector<int> blockOf;
    computeBlocks(blockOf);
    bool changed = false;
    int start = 0;
    int total = (int)quads.size();
    while (start < total) {
        int end = start;
        while (end < total && blockOf[end] == blockOf[start]) end++;
        map<string, string> avail;
        for (int i = start; i < end; i++) {
            Quad& q = quads[i];
            if (q.op == "TEMP" || q.op == "LABEL") continue;
            for (map<string, string>::iterator it = avail.begin(); it != avail.end();) {
                if (it->second == q.res || it->first.find("\x01" + q.res + "\x01") != string::npos) {
                    it = avail.erase(it);
                }
                else ++it;
            }
            if (isComputeOp(q.op)) {
                string key = makeCseKey(q.op, q.a1, q.a2);
                map<string, string>::iterator it = avail.find(key);
                if (it != avail.end()) {
                    q.op = "MOV";
                    q.a1 = it->second;
                    q.a2 = "-";
                    changed = true;
                }
                else {
                    avail[key] = q.res;
                }
            }
        }
        start = end;
    }
    return changed;
}

static bool loopInvariantMotion() {
    map<string, int> labelPos;
    for (int i = 0; i < (int)quads.size(); i++) {
        if (quads[i].op == "LABEL") labelPos[quads[i].res] = i;
    }
    for (int j = 0; j < (int)quads.size(); j++) {
        if (quads[j].op != "JMP") continue;
        map<string, int>::iterator lp = labelPos.find(quads[j].res);
        if (lp == labelPos.end() || lp->second >= j) continue;
        int h = lp->second;
        vector<int> blockOf;
        computeBlocks(blockOf);
        int headerBlock = blockOf[h];
        map<string, vector<int> > defsOf = collectDefs();
        vector<int> hoist;
        for (int i = h + 1; i < j; i++) {
            if (blockOf[i] == headerBlock) continue;
            Quad& q = quads[i];
            if (!isComputeOp(q.op)) continue;
            bool invariant = true;
            string ops[2];
            ops[0] = q.a1;
            ops[1] = q.a2;
            for (int k = 0; k < 2 && invariant; k++) {
                if (!isTemp(ops[k]) && !isSymbol(ops[k])) continue;
                map<string, vector<int> >::iterator d = defsOf.find(ops[k]);
                if (d == defsOf.end()) continue;
                for (int m = 0; m < (int)d->second.size(); m++) {
                    if (d->second[m] > h && d->second[m] < j) {
                        invariant = false;
                        break;
                    }
                }
            }
            if (invariant && q.op != "DIV") hoist.push_back(i);
        }
        if (hoist.empty()) continue;
        map<string, int> tempIdx;
        for (int i = 0; i < (int)quads.size(); i++) {
            if (quads[i].op == "TEMP") tempIdx[quads[i].res] = i;
        }
        set<int> move;
        for (int k = 0; k < (int)hoist.size(); k++) {
            move.insert(hoist[k]);
            map<string, int>::iterator t = tempIdx.find(quads[hoist[k]].res);
            if (t != tempIdx.end()) move.insert(t->second);
        }
        vector<Quad> next;
        for (int i = 0; i < (int)quads.size(); i++) {
            if (move.find(i) != move.end()) continue;
            if (i == h) {
                for (int k = 0; k < (int)hoist.size(); k++) {
                    int ti = tempIdx[quads[hoist[k]].res];
                    next.push_back(quads[ti]);
                    next.push_back(quads[hoist[k]]);
                }
            }
            next.push_back(quads[i]);
        }
        quads = next;
        return true;
    }
    return false;
}

static void optimize() {
    for (int iter = 0; iter < 10; iter++) {
        int before = (int)quads.size();
        foldAndPropagate();
        bool c0 = algebraicSimplify();
        vector<int> blockOf;
        computeBlocks(blockOf);
        map<string, vector<int> > defsOf = collectDefs();
        vector<set<int> > blockIn;
        reachingDefs(blockOf, defsOf, blockIn);
        globalPropagate(blockOf, blockIn);
        bool c6 = cseLocal();
        removeDeadTemps();
        bool c1 = removeUnreachable();
        bool c2 = threadJumps();
        bool c3 = removeRedundantJumps();
        bool c4 = cleanupLabels();
        bool c5 = foldConstantJumps();
        bool c7 = loopInvariantMotion();
        if ((int)quads.size() == before && !c0 && !c1 && !c2 && !c3 && !c4 && !c5 && !c6 && !c7) break;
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
