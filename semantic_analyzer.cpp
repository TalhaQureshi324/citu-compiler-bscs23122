#include "parser.h"
#include <set>
#include <cstdio>
#include <climits>
#include <stdexcept>

struct Sym {
    int id;
    string name, kind, type, owner;
    int scope, slot, line;
};
struct Scope {
    int id, parent;
    map<string, int> names;
};
struct FieldD {
    string name, type;
    int offset;
};
struct ClassD {
    string name;
    int parent;
    vector<FieldD> fields;
};
struct Ctx {
    int loopDepth;
    int switchDepth;
};
struct Flow {
    set<int> facts;
    bool reachable;
};

static vector<Sym> symbols;
static vector<Scope> scopes;
static vector<ClassD> classes;
static vector<Node*> classNodes;
static map<string, int> classIds;
static map<int, vector<int> > objectFieldSyms;
static vector<string> diags;
static int symCount = 0, scopeCount = 0, curSlot = 0;
static set<int> assigned;
static vector<vector<set<int> > > continueStack;

static void report(int line, const string& msg) {
    diags.push_back("Semantic error (line " + to_string(line) + "): " + msg);
}

static bool isIntType(const string& t) {
    return t == "int16" || t == "int32" || t == "uint16" || t == "uint32";
}
static string internalType(const string& t) {
    if (isIntType(t)) return "integer";
    return t;
}
static bool rangeOk(const string& t, long long v) {
    if (t == "int16") return v >= -32768 && v <= 32767;
    if (t == "uint16") return v >= 0 && v <= 65535;
    if (t == "int32") return v >= -2147483648LL && v <= 2147483647LL;
    if (t == "uint32") return v >= 0 && v <= 4294967295LL;
    return true;
}
static long long charCode(const string& lex) {
    if (lex.length() >= 4 && lex[1] == '\\') {
        char e = lex[2];
        if (e == 'n') return 10;
        if (e == 't') return 9;
        if (e == 'r') return 13;
        if (e == '0') return 0;
        if (e == '\\') return 92;
        if (e == '\'') return 39;
    }
    return (long long)(unsigned char)lex[1];
}

static bool constEval(Node* n, long long& out) {
    if (n->kind == "Int") {
        try {
            out = stoll(n->text);
        }
        catch (...) {
            return false;
        }
        return true;
    }
    if (n->kind == "Char") {
        out = charCode(n->text);
        return true;
    }
    if (n->kind == "Unary" && n->text == "-") {
        long long v;
        if (constEval(n->kids[0], v)) {
            if (v == LLONG_MIN) {
                report(n->line, "negation overflows the signed 64-bit range");
                return false;
            }
            out = -v;
            return true;
        }
        return false;
    }
    if (n->kind == "Binary") {
        string op = n->text;
        if (op == "+" || op == "-" || op == "*" || op == "/") {
            long long a, b;
            if (constEval(n->kids[0], a) && constEval(n->kids[1], b)) {
                if (op == "+") {
                    if (__builtin_add_overflow(a, b, &out)) {
                        report(n->line, "constant addition overflows the signed 64-bit range");
                        return false;
                    }
                    return true;
                }
                if (op == "-") {
                    if (__builtin_sub_overflow(a, b, &out)) {
                        report(n->line, "constant subtraction overflows the signed 64-bit range");
                        return false;
                    }
                    return true;
                }
                if (op == "*") {
                    if (__builtin_mul_overflow(a, b, &out)) {
                        report(n->line, "constant multiplication overflows the signed 64-bit range");
                        return false;
                    }
                    return true;
                }
                if (b == 0) {
                    report(n->line, "division by constant zero");
                    return false;
                }
                if (a == LLONG_MIN && b == -1) {
                    report(n->line, "division overflows the signed 64-bit range");
                    return false;
                }
                out = a / b;
                return true;
            }
        }
    }
    return false;
}

static int newScope(int parent) {
    Scope s;
    s.id = scopeCount;
    s.parent = parent;
    scopes.push_back(s);
    return scopeCount++;
}

static int declare(int scopeIdx, const string& name, const string& kind, const string& type, const string& owner, int line) {
    if (scopes[scopeIdx].names.count(name)) {
        report(line, "duplicate declaration of '" + name + "' in the same scope");
        return -1;
    }
    Sym s;
    s.id = symCount++;
    s.name = name;
    s.kind = kind;
    s.type = type;
    s.owner = owner;
    s.scope = scopeIdx;
    s.slot = -1;
    s.line = line;
    scopes[scopeIdx].names[name] = s.id;
    symbols.push_back(s);
    return s.id;
}

static int lookup(int scopeIdx, const string& name) {
    int s = scopeIdx;
    while (s != -1) {
        if (scopes[s].names.count(name)) return scopes[s].names[name];
        s = scopes[s].parent;
    }
    return -1;
}

static void collectClasses(Node* prog) {
    for (int i = 0; i < (int)prog->kids.size(); i++) {
        Node* k = prog->kids[i];
        if (k->kind != "Class") continue;
        if (classIds.count(k->text)) {
            report(k->line, "duplicate class '" + k->text + "'");
            continue;
        }
        classIds[k->text] = (int)classes.size();
        ClassD c;
        c.name = k->text;
        c.parent = -1;
        classes.push_back(c);
        classNodes.push_back(k);
    }
    for (int i = 0; i < (int)classNodes.size(); i++) {
        string p = classNodes[i]->type;
        if (p == "") continue;
        if (classIds.find(p) == classIds.end()) {
            report(classNodes[i]->line, "unknown parent class '" + p + "'");
        }
        else if (classIds[p] >= i) {
            report(classNodes[i]->line, "parent class '" + p + "' must be declared before '" + classNodes[i]->text + "'");
        }
        else {
            classes[i].parent = classIds[p];
        }
    }
    for (int i = 0; i < (int)classes.size(); i++) {
        if (classes[i].parent != -1) {
            classes[i].fields = classes[classes[i].parent].fields;
        }
        Node* cn = classNodes[i];
        for (int k = 0; k < (int)cn->kids.size(); k++) {
            Node* m = cn->kids[k];
            bool dup = false;
            for (int j = 0; j < (int)classes[i].fields.size(); j++) {
                if (classes[i].fields[j].name == m->text) {
                    dup = true;
                    break;
                }
            }
            if (dup) {
                report(m->line, "duplicate field '" + m->text + "' in class '" + classes[i].name + "' (including inherited fields)");
                continue;
            }
            FieldD f;
            f.name = m->text;
            f.type = m->type;
            f.offset = (int)classes[i].fields.size();
            classes[i].fields.push_back(f);
        }
    }
}

static bool checkAssign(const string& dst, const string& src, Node* value, int line) {
    if (dst == "error" || src == "error") return true;
    if (isIntType(dst)) {
        if (src == "integer") {
            long long v;
            if (constEval(value, v) && !rangeOk(dst, v)) {
                report(line, "constant " + to_string(v) + " is out of range for " + dst);
                return false;
            }
            return true;
        }
        if (src == "bool") report(line, "cannot assign bool to " + dst);
        else if (src == "char") report(line, "cannot assign char to " + dst + " (no implicit char-to-int conversion)");
        else report(line, "cannot assign " + src + " to " + dst);
        return false;
    }
    if (dst == "char") {
        if (src == "char") return true;
        if (src == "integer") report(line, "cannot assign integer to char, use a character literal");
        else if (src == "bool") report(line, "cannot assign bool to char");
        else report(line, "cannot assign " + src + " to " + dst);
        return false;
    }
    return true;
}

static string checkExpr(Node* n, int scopeIdx, Ctx ctx);

static int resolveMember(Node* n, int scopeIdx) {
    int oid = lookup(scopeIdx, n->text);
    if (oid == -1) {
        report(n->line, "undeclared variable '" + n->text + "'");
        return -1;
    }
    if (symbols[oid].kind != "object") {
        report(n->line, "member access on non-object variable '" + n->text + "'");
        return -1;
    }
    string cname = symbols[oid].type.substr(6);
    map<string, int>::iterator cit = classIds.find(cname);
    if (cit == classIds.end()) {
        report(n->line, "unknown class '" + cname + "'");
        return -1;
    }
    int cid = cit->second;
    int idx = -1;
    for (int i = 0; i < (int)classes[cid].fields.size(); i++) {
        if (classes[cid].fields[i].name == n->type) {
            idx = i;
            break;
        }
    }
    if (idx == -1) {
        report(n->line, "class '" + cname + "' has no field '" + n->type + "'");
        return -1;
    }
    return objectFieldSyms[oid][idx];
}

static string checkExpr(Node* n, int scopeIdx, Ctx ctx) {
    if (n->kind == "Int") {
        try {
            stoll(n->text);
        }
        catch (...) {
            report(n->line, "integer literal '" + n->text + "' does not fit in the signed 64-bit range");
        }
        return "integer";
    }
    if (n->kind == "Char") return "char";
    if (n->kind == "Var") {
        int id = lookup(scopeIdx, n->text);
        if (id == -1) {
            report(n->line, "undeclared variable '" + n->text + "'");
            return "error";
        }
        if (symbols[id].kind == "object") {
            report(n->line, "bare object name '" + n->text + "' is not a value, use object.field");
            return "error";
        }
        if (assigned.find(id) == assigned.end()) {
            report(n->line, "read of possibly unassigned variable '" + n->text + "'");
        }
        return internalType(symbols[id].type);
    }
    if (n->kind == "Member") {
        int fs = resolveMember(n, scopeIdx);
        if (fs == -1) return "error";
        if (assigned.find(fs) == assigned.end()) {
            report(n->line, "read of possibly uninitialized field '" + n->text + "." + n->type + "'");
        }
        return internalType(symbols[fs].type);
    }
    if (n->kind == "Unary") {
        string t = checkExpr(n->kids[0], scopeIdx, ctx);
        if (t == "error") return "error";
        if (n->text == "-") {
            if (t == "integer") return "integer";
            report(n->line, "unary '-' requires an integer operand, got " + t);
            return "error";
        }
        if (t == "bool" || t == "integer") return "bool";
        report(n->line, "'not' requires a bool or integer operand, got " + t);
        return "error";
    }
    if (n->kind == "Binary") {
        string op = n->text;
        string lt = checkExpr(n->kids[0], scopeIdx, ctx);
        string rt = checkExpr(n->kids[1], scopeIdx, ctx);
        if (lt == "error" || rt == "error") return "error";
        if (op == "+" || op == "-" || op == "*" || op == "/") {
            if (lt == "integer" && rt == "integer") return "integer";
            report(n->line, "arithmetic '" + op + "' requires integer operands, got " + lt + " and " + rt);
            return "error";
        }
        if (op == "<" || op == "<=" || op == ">" || op == ">=") {
            if ((lt == "integer" && rt == "integer") || (lt == "char" && rt == "char")) return "bool";
            report(n->line, "ordering '" + op + "' requires two integers or two chars, got " + lt + " and " + rt);
            return "error";
        }
        if (op == "=" || op == "!=") {
            if (lt == "integer" && rt == "integer") return "bool";
            if (lt == "char" && rt == "char") return "bool";
            if (lt == "bool" && rt == "bool") return "bool";
            report(n->line, "cannot compare " + lt + " and " + rt + " with '" + op + "'");
            return "error";
        }
        if (op == "and" || op == "or") {
            if ((lt == "bool" || lt == "integer") && (rt == "bool" || rt == "integer")) return "bool";
            report(n->line, "'" + op + "' requires bool or integer operands, got " + lt + " and " + rt);
            return "error";
        }
    }
    return "error";
}

static void checkCond(Node* n, int scopeIdx, Ctx ctx) {
    string t = checkExpr(n, scopeIdx, ctx);
    if (t != "error" && t != "bool" && t != "integer") {
        report(n->line, "condition must be integer or bool, got " + t);
    }
}

static void checkBlock(Node* block, int parentScope, Ctx ctx, const Flow& in, Flow& out);

static void checkAssignNode(Node* n, int scopeIdx, Ctx ctx, const Flow& in, Flow& out) {
    assigned = in.facts;
    out = in;
    Node* tgt = n->kids[0];
    Node* val = n->kids[1];
    if (tgt->kind == "Var") {
        int id = lookup(scopeIdx, tgt->text);
        if (id == -1) {
            report(tgt->line, "undeclared variable '" + tgt->text + "'");
            checkExpr(val, scopeIdx, ctx);
            return;
        }
        if (symbols[id].kind == "object") {
            report(n->line, "whole-object assignment to '" + tgt->text + "' is not allowed");
            checkExpr(val, scopeIdx, ctx);
            return;
        }
        string vt = checkExpr(val, scopeIdx, ctx);
        if (checkAssign(symbols[id].type, vt, val, n->line)) {
            out.facts.insert(id);
        }
        return;
    }
    int fs = resolveMember(tgt, scopeIdx);
    string vt = checkExpr(val, scopeIdx, ctx);
    if (fs == -1) return;
    if (checkAssign(symbols[fs].type, vt, val, n->line)) {
        out.facts.insert(fs);
    }
}

static void checkStmt(Node* n, int scopeIdx, Ctx ctx, const Flow& in, Flow& out) {
    assigned = in.facts;
    out = in;
    if (n->kind == "Decl") {
        int id = declare(scopeIdx, n->text, "scalar", n->type, "-", n->line);
        if (id != -1) {
            symbols[id].slot = curSlot++;
            out.facts.erase(id);
        }
    }
    else if (n->kind == "ObjectDecl") {
        string cname = n->type;
        if (classIds.find(cname) == classIds.end()) {
            report(n->line, "unknown class '" + cname + "' in declaration of '" + n->text + "'");
        }
        int oid = declare(scopeIdx, n->text, "object", "class:" + cname, "-", n->line);
        if (oid != -1) {
            out.facts.erase(oid);
            map<string, int>::iterator cit = classIds.find(cname);
            if (cit != classIds.end()) {
                vector<int> fieldIds;
                int cid = cit->second;
                for (int f = 0; f < (int)classes[cid].fields.size(); f++) {
                    int fid = declare(scopeIdx, classes[cid].fields[f].name, "field", classes[cid].fields[f].type, "s" + to_string(oid), n->line);
                    if (fid == -1) continue;
                    symbols[fid].slot = curSlot++;
                    fieldIds.push_back(fid);
                    out.facts.erase(fid);
                }
                objectFieldSyms[oid] = fieldIds;
            }
        }
    }
    else if (n->kind == "Assign") {
        checkAssignNode(n, scopeIdx, ctx, in, out);
    }
    else if (n->kind == "While") {
        checkCond(n->kids[0], scopeIdx, ctx);
        Ctx bodyCtx = ctx;
        bodyCtx.loopDepth++;
        continueStack.push_back(vector<set<int> >());
        Flow bin = in;
        Flow bout;
        checkBlock(n->kids[1], scopeIdx, bodyCtx, bin, bout);
        continueStack.pop_back();
        out = in;
    }
    else if (n->kind == "For") {
        Flow finit;
        checkAssignNode(n->kids[0], scopeIdx, ctx, in, finit);
        assigned = finit.facts;
        checkCond(n->kids[1], scopeIdx, ctx);
        Ctx bodyCtx = ctx;
        bodyCtx.loopDepth++;
        continueStack.push_back(vector<set<int> >());
        Flow bin = finit;
        Flow bout;
        checkBlock(n->kids[3], scopeIdx, bodyCtx, bin, bout);
        vector<set<int> > conts = continueStack.back();
        continueStack.pop_back();
        vector<set<int> > paths;
        if (bout.reachable) paths.push_back(bout.facts);
        for (int c = 0; c < (int)conts.size(); c++) paths.push_back(conts[c]);
        if (!paths.empty()) {
            set<int> upd = paths[0];
            for (int c = 1; c < (int)paths.size(); c++) {
                for (set<int>::iterator it = upd.begin(); it != upd.end();) {
                    if (paths[c].find(*it) == paths[c].end()) it = upd.erase(it);
                    else ++it;
                }
            }
            Flow fupd;
            fupd.facts = upd;
            fupd.reachable = true;
            Flow fupdOut;
            checkAssignNode(n->kids[2], scopeIdx, ctx, fupd, fupdOut);
        }
        out = finit;
    }
    else if (n->kind == "If") {
        vector<Flow> exits;
        bool hasElse = false;
        for (int i = 0; i < (int)n->kids.size(); i++) {
            Node* k = n->kids[i];
            if (k->kind == "Branch") {
                assigned = in.facts;
                checkCond(k->kids[0], scopeIdx, ctx);
                Flow bo;
                checkBlock(k->kids[1], scopeIdx, ctx, in, bo);
                if (bo.reachable) exits.push_back(bo);
            }
            else {
                Flow eo;
                checkBlock(k, scopeIdx, ctx, in, eo);
                if (eo.reachable) exits.push_back(eo);
                hasElse = true;
            }
        }
        if (!hasElse) exits.push_back(in);
        if (exits.empty()) {
            out.reachable = false;
            return;
        }
        out.reachable = true;
        set<int> inter = exits[0].facts;
        for (int i = 1; i < (int)exits.size(); i++) {
            for (set<int>::iterator it = inter.begin(); it != inter.end();) {
                if (exits[i].facts.find(*it) == exits[i].facts.end()) it = inter.erase(it);
                else ++it;
            }
        }
        out.facts = inter;
    }
    else if (n->kind == "Switch") {
        assigned = in.facts;
        string st = checkExpr(n->kids[0], scopeIdx, ctx);
        if (st != "error" && st != "integer") {
            report(n->kids[0]->line, "switch selector must be integer, got " + st);
        }
        Ctx caseCtx = ctx;
        caseCtx.switchDepth++;
        set<long long> seen;
        for (int i = 1; i < (int)n->kids.size(); i++) {
            Node* k = n->kids[i];
            if (k->kind == "Case") {
                bool ok = true;
                long long v = 0;
                try {
                    v = stoll(k->kids[0]->text);
                }
                catch (...) {
                    ok = false;
                    report(k->kids[0]->line, "case label '" + k->kids[0]->text + "' does not fit in the signed 64-bit range");
                }
                if (ok && !seen.insert(v).second) {
                    report(k->line, "duplicate case label '" + k->kids[0]->text + "'");
                }
                Flow bin = in;
                Flow bout;
                checkBlock(k->kids[1], scopeIdx, caseCtx, bin, bout);
            }
            else {
                Flow bin = in;
                Flow bout;
                checkBlock(k, scopeIdx, caseCtx, bin, bout);
            }
        }
        out = in;
    }
    else if (n->kind == "Break") {
        if (ctx.loopDepth == 0 && ctx.switchDepth == 0) report(n->line, "break outside a loop or switch");
        out.reachable = false;
    }
    else if (n->kind == "Continue") {
        if (ctx.loopDepth == 0) {
            report(n->line, "continue outside a loop");
        }
        else {
            continueStack.back().push_back(in.facts);
        }
        out.reachable = false;
    }
    else if (n->kind == "Print") {
        assigned = in.facts;
        string t = checkExpr(n->kids[0], scopeIdx, ctx);
        if (t != "error" && t != "integer" && t != "char" && t != "bool") {
            report(n->line, "print requires integer, char or bool, got " + t);
        }
        out = in;
    }
    else if (n->kind == "Block") {
        checkBlock(n, scopeIdx, ctx, in, out);
    }
}

static void checkBlock(Node* block, int parentScope, Ctx ctx, const Flow& in, Flow& out) {
    int sc = newScope(parentScope);
    Flow cur = in;
    for (int i = 0; i < (int)block->kids.size(); i++) {
        Flow so;
        checkStmt(block->kids[i], sc, ctx, cur, so);
        cur = so;
    }
    out = cur;
}

static void printSymbols() {
    cout << "SYMBOL TABLE" << endl;
    cout << "id  name       kind    type            scope  owner     slot  line" << endl;
    for (int i = 0; i < (int)symbols.size(); i++) {
        Sym s = symbols[i];
        string slot = (s.slot == -1) ? "-" : to_string(s.slot);
        printf("%-3d %-10s %-7s %-15s %-6d %-9s %-5s %d\n", s.id, s.name.c_str(), s.kind.c_str(), s.type.c_str(), s.scope, s.owner.c_str(), slot.c_str(), s.line);
    }
}

static void printClasses() {
    cout << endl;
    cout << "CLASS TABLE" << endl;
    for (int i = 0; i < (int)classes.size(); i++) {
        cout << "c" << i << " " << classes[i].name << " parent=";
        if (classes[i].parent == -1) cout << "-";
        else cout << "c" << classes[i].parent;
        cout << " fields=[";
        for (int j = 0; j < (int)classes[i].fields.size(); j++) {
            if (j > 0) cout << ", ";
            cout << classes[i].fields[j].name << ":" << classes[i].fields[j].type << "@" << classes[i].fields[j].offset;
        }
        cout << "]" << endl;
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cout << "usage: semantic_analyzer <program.citu>" << endl;
        return 1;
    }
    ifstream input(argv[1]);
    if (!input) {
        cout << "Could not open input file: " << argv[1] << endl;
        return 1;
    }
    string code((istreambuf_iterator<char>(input)), istreambuf_iterator<char>());
    string lexError;
    vector<Token> tokens = tokenize(code, lexError);
    if (lexError != "") {
        cout << lexError << endl;
        cout << "Lexical analysis failed." << endl;
        return 1;
    }
    string error;
    int errLine = 0, errCol = 0;
    PNode* root = parseTokens(tokens, error, errLine, errCol);
    if (root == NULL) {
        cout << "Syntax error at line " << errLine << ", column " << errCol << ": " << error << endl;
        cout << "Parsing failed." << endl;
        return 1;
    }
    Node* ast = buildAst(root);
    collectClasses(ast);
    Ctx mainCtx;
    mainCtx.loopDepth = 0;
    mainCtx.switchDepth = 0;
    int mainScope = newScope(-1);
    Flow mainIn;
    mainIn.reachable = true;
    Flow mainOut;
    for (int i = 0; i < (int)ast->kids.size(); i++) {
        Node* k = ast->kids[i];
        if (k->kind != "Class") {
            checkStmt(k, mainScope, mainCtx, mainIn, mainOut);
            mainIn = mainOut;
        }
    }
    printSymbols();
    printClasses();
    cout << endl;
    if (diags.empty()) {
        cout << "Semantic analysis passed." << endl;
    }
    else {
        for (int i = 0; i < (int)diags.size(); i++) {
            cout << diags[i] << endl;
        }
        cout << "Semantic analysis failed with " << diags.size() << " error(s)." << endl;
    }
    return diags.empty() ? 0 : 1;
}
