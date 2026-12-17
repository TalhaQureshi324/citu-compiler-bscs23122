#ifndef PARSER_H
#define PARSER_H
#include "lexer.h"
#include <map>
#include <set>

struct Node {
    int id;
    int line;
    int symbolId;
    string kind;
    string text;
    string type;
    vector<Node*> kids;
    Node(string k) { id = 0; line = 0; symbolId = -1; kind = k; }
    Node(string k, string t) { id = 0; line = 0; symbolId = -1; kind = k; text = t; }
};

struct PNode {
    string sym;
    string lex;
    int line;
    int prod;
    vector<PNode*> kids;
    PNode(string s) { sym = s; lex = ""; line = 0; prod = 0; }
};

static vector<string> LHS;
static vector<vector<string> > RHS;
static map<pair<string, string>, int> M;
static set<string> NONTERMS;

static void addProd(const string& lhs, vector<string> rhs) {
    LHS.push_back(lhs);
    RHS.push_back(rhs);
    NONTERMS.insert(lhs);
}

static vector<string> setD() {
    vector<string> v;
    v.push_back("int16"); v.push_back("int32"); v.push_back("uint16"); v.push_back("uint32");
    v.push_back("char");
    return v;
}
static vector<string> setS() {
    vector<string> v = setD();
    v.push_back("ID"); v.push_back("agr"); v.push_back("break"); v.push_back("continue");
    v.push_back("for"); v.push_back("jabtak"); v.push_back("object"); v.push_back("print");
    v.push_back("shuru"); v.push_back("switch");
    return v;
}
static vector<string> setQ() {
    vector<string> v = setS();
    v.push_back("EOF"); v.push_back("khtm");
    return v;
}
static vector<string> setO() {
    vector<string> v;
    v.push_back("("); v.push_back("CHAR_LIT"); v.push_back("ID"); v.push_back("INT_LIT");
    return v;
}
static vector<string> setE() {
    vector<string> v = setO();
    v.push_back("-"); v.push_back("not");
    return v;
}
static vector<string> setR() {
    vector<string> v;
    v.push_back("="); v.push_back("!="); v.push_back("<"); v.push_back("<=");
    v.push_back(">"); v.push_back(">=");
    return v;
}
static vector<string> setX() {
    vector<string> v = setQ();
    v.push_back(")"); v.push_back(";");
    return v;
}
static vector<string> setA() {
    vector<string> v = setX();
    v.push_back("and"); v.push_back("or");
    return v;
}
static vector<string> setB() {
    vector<string> v = setA();
    vector<string> r = setR();
    v.insert(v.end(), r.begin(), r.end());
    return v;
}
static vector<string> setU() {
    vector<string> v = setB();
    v.push_back("+"); v.push_back("-"); v.push_back("*"); v.push_back("/");
    return v;
}

static void addRow(const string& nt, vector<string> look, int prod) {
    for (int i = 0; i < (int)look.size(); i++) {
        M[make_pair(nt, look[i])] = prod;
    }
}

static void initGrammar() {
    if (!LHS.empty()) return;
    addProd("PROGRAM", {"CLASSES", "SLIST", "EOF"});
    addProd("CLASSES", {"CLASS", "CLASSES"});
    addProd("CLASSES", {});
    addProd("CLASS", {"class", "ID", "BASE", "shuru", "FIELDS", "khtm"});
    addProd("BASE", {"extends", "ID"});
    addProd("BASE", {});
    addProd("FIELDS", {"FIELD", "FIELDS"});
    addProd("FIELDS", {});
    addProd("FIELD", {"TYPE", "ID"});
    addProd("SLIST", {"ST", "SLIST"});
    addProd("SLIST", {});
    addProd("ST", {"DS"});
    addProd("ST", {"OD"});
    addProd("ST", {"AS"});
    addProd("ST", {"WS"});
    addProd("ST", {"FS"});
    addProd("ST", {"IS"});
    addProd("ST", {"SW"});
    addProd("ST", {"BS"});
    addProd("ST", {"CS"});
    addProd("ST", {"PS"});
    addProd("ST", {"CST"});
    addProd("DS", {"TYPE", "ID"});
    addProd("OD", {"object", "ID", "ID"});
    addProd("TYPE", {"int16"});
    addProd("TYPE", {"int32"});
    addProd("TYPE", {"uint16"});
    addProd("TYPE", {"uint32"});
    addProd("TYPE", {"char"});
    addProd("AS", {"REF", "medalo", "EX"});
    addProd("REF", {"ID", "REF_TAIL"});
    addProd("REF_TAIL", {".", "ID"});
    addProd("REF_TAIL", {});
    addProd("CST", {"shuru", "SLIST", "khtm"});
    addProd("WS", {"jabtak", "(", "EX", ")", "CST"});
    addProd("FS", {"for", "(", "AS", ";", "EX", ";", "AS", ")", "CST"});
    addProd("IS", {"agr", "(", "EX", ")", "CST", "IT"});
    addProd("IT", {"wrna", "(", "EX", ")", "CST", "IT"});
    addProd("IT", {"wrna_phir", "CST"});
    addProd("IT", {});
    addProd("SW", {"switch", "(", "EX", ")", "shuru", "CASES", "DEFAULT_OPT", "khtm"});
    addProd("CASES", {"CASE", "CASES"});
    addProd("CASES", {});
    addProd("CASE", {"case", "INT_LIT", ":", "CST"});
    addProd("DEFAULT_OPT", {"default", ":", "CST"});
    addProd("DEFAULT_OPT", {});
    addProd("BS", {"break"});
    addProd("CS", {"continue"});
    addProd("PS", {"print", "(", "EX", ")"});
    addProd("EX", {"AND_EXPR", "OR_TAIL"});
    addProd("OR_TAIL", {"or", "AND_EXPR", "OR_TAIL"});
    addProd("OR_TAIL", {});
    addProd("AND_EXPR", {"REL_EXPR", "AND_TAIL"});
    addProd("AND_TAIL", {"and", "REL_EXPR", "AND_TAIL"});
    addProd("AND_TAIL", {});
    addProd("REL_EXPR", {"ADD", "REL_TAIL"});
    addProd("REL_TAIL", {"REL", "ADD"});
    addProd("REL_TAIL", {});
    addProd("REL", {"="});
    addProd("REL", {"!="});
    addProd("REL", {"<"});
    addProd("REL", {"<="});
    addProd("REL", {">"});
    addProd("REL", {">="});
    addProd("ADD", {"TERM", "ADD_TAIL"});
    addProd("ADD_TAIL", {"+", "TERM", "ADD_TAIL"});
    addProd("ADD_TAIL", {"-", "TERM", "ADD_TAIL"});
    addProd("ADD_TAIL", {});
    addProd("TERM", {"UNARY", "TERM_TAIL"});
    addProd("TERM_TAIL", {"*", "UNARY", "TERM_TAIL"});
    addProd("TERM_TAIL", {"/", "UNARY", "TERM_TAIL"});
    addProd("TERM_TAIL", {});
    addProd("UNARY", {"-", "UNARY"});
    addProd("UNARY", {"not", "UNARY"});
    addProd("UNARY", {"ATOM"});
    addProd("ATOM", {"REF"});
    addProd("ATOM", {"INT_LIT"});
    addProd("ATOM", {"CHAR_LIT"});
    addProd("ATOM", {"(", "EX", ")"});

    vector<string> S = setS();
    vector<string> Q = setQ();
    vector<string> D = setD();
    vector<string> O = setO();
    vector<string> E = setE();
    vector<string> R = setR();
    vector<string> X = setX();
    vector<string> A = setA();
    vector<string> B = setB();
    vector<string> U = setU();
    vector<string> Cset = setB();
    Cset.push_back("+");
    Cset.push_back("-");
    vector<string> shuruOnly; shuruOnly.push_back("shuru");
    vector<string> classOnly; classOnly.push_back("class");
    vector<string> extendsOnly; extendsOnly.push_back("extends");
    vector<string> objectOnly; objectOnly.push_back("object");
    vector<string> khtmOnly; khtmOnly.push_back("khtm");
    vector<string> eofKhtm; eofKhtm.push_back("EOF"); eofKhtm.push_back("khtm");
    vector<string> idOnly; idOnly.push_back("ID");
    vector<string> dotOnly; dotOnly.push_back(".");
    vector<string> Umedalo; Umedalo = U; Umedalo.push_back("medalo");
    vector<string> jabtakOnly; jabtakOnly.push_back("jabtak");
    vector<string> forOnly; forOnly.push_back("for");
    vector<string> agrOnly; agrOnly.push_back("agr");
    vector<string> switchOnly; switchOnly.push_back("switch");
    vector<string> breakOnly; breakOnly.push_back("break");
    vector<string> continueOnly; continueOnly.push_back("continue");
    vector<string> printOnly; printOnly.push_back("print");
    vector<string> wrnaOnly; wrnaOnly.push_back("wrna");
    vector<string> wrnaPhirOnly; wrnaPhirOnly.push_back("wrna_phir");
    vector<string> caseOnly; caseOnly.push_back("case");
    vector<string> defaultKhtm; defaultKhtm.push_back("default"); defaultKhtm.push_back("khtm");
    vector<string> defaultOnly; defaultOnly.push_back("default");
    vector<string> orOnly; orOnly.push_back("or");
    vector<string> Xor; Xor = X; Xor.push_back("or");
    vector<string> andOnly; andOnly.push_back("and");
    vector<string> plusOnly; plusOnly.push_back("+");
    vector<string> minusOnly; minusOnly.push_back("-");
    vector<string> starOnly; starOnly.push_back("*");
    vector<string> slashOnly; slashOnly.push_back("/");
    vector<string> lparOnly; lparOnly.push_back("(");
    vector<string> intLitOnly; intLitOnly.push_back("INT_LIT");
    vector<string> charLitOnly; charLitOnly.push_back("CHAR_LIT");
    vector<string> t16; t16.push_back("int16");
    vector<string> t32; t32.push_back("int32");
    vector<string> tu16; tu16.push_back("uint16");
    vector<string> tu32; tu32.push_back("uint32");
    vector<string> tch; tch.push_back("char");

    S.push_back("class"); S.push_back("EOF");
    addRow("PROGRAM", S, 1);
    addRow("CLASSES", classOnly, 2);
    S.pop_back(); S.pop_back();
    S.push_back("EOF");
    addRow("CLASSES", S, 3);
    addRow("CLASS", classOnly, 4);
    addRow("BASE", extendsOnly, 5);
    addRow("BASE", shuruOnly, 6);
    addRow("FIELDS", D, 7);
    addRow("FIELDS", khtmOnly, 8);
    addRow("FIELD", D, 9);
    addRow("SLIST", setS(), 10);
    addRow("SLIST", eofKhtm, 11);
    addRow("ST", D, 12);
    addRow("ST", objectOnly, 13);
    addRow("ST", idOnly, 14);
    addRow("ST", jabtakOnly, 15);
    addRow("ST", forOnly, 16);
    addRow("ST", agrOnly, 17);
    addRow("ST", switchOnly, 18);
    addRow("ST", breakOnly, 19);
    addRow("ST", continueOnly, 20);
    addRow("ST", printOnly, 21);
    addRow("ST", shuruOnly, 22);
    addRow("DS", D, 23);
    addRow("OD", objectOnly, 24);
    addRow("TYPE", t16, 25);
    addRow("TYPE", t32, 26);
    addRow("TYPE", tu16, 27);
    addRow("TYPE", tu32, 28);
    addRow("TYPE", tch, 29);
    addRow("AS", idOnly, 30);
    addRow("REF", idOnly, 31);
    addRow("REF_TAIL", dotOnly, 32);
    addRow("REF_TAIL", Umedalo, 33);
    addRow("CST", shuruOnly, 34);
    addRow("WS", jabtakOnly, 35);
    addRow("FS", forOnly, 36);
    addRow("IS", agrOnly, 37);
    addRow("IT", wrnaOnly, 38);
    addRow("IT", wrnaPhirOnly, 39);
    addRow("IT", Q, 40);
    addRow("SW", switchOnly, 41);
    addRow("CASES", caseOnly, 42);
    addRow("CASES", defaultKhtm, 43);
    addRow("CASE", caseOnly, 44);
    addRow("DEFAULT_OPT", defaultOnly, 45);
    addRow("DEFAULT_OPT", khtmOnly, 46);
    addRow("BS", breakOnly, 47);
    addRow("CS", continueOnly, 48);
    addRow("PS", printOnly, 49);
    addRow("EX", E, 50);
    addRow("OR_TAIL", orOnly, 51);
    addRow("OR_TAIL", X, 52);
    addRow("AND_EXPR", E, 53);
    addRow("AND_TAIL", andOnly, 54);
    addRow("AND_TAIL", Xor, 55);
    addRow("REL_EXPR", E, 56);
    addRow("REL_TAIL", R, 57);
    addRow("REL_TAIL", A, 58);
    addRow("REL", {"="}, 59);
    addRow("REL", {"!="}, 60);
    addRow("REL", {"<"}, 61);
    addRow("REL", {"<="}, 62);
    addRow("REL", {">"}, 63);
    addRow("REL", {">="}, 64);
    addRow("ADD", E, 65);
    addRow("ADD_TAIL", plusOnly, 66);
    addRow("ADD_TAIL", minusOnly, 67);
    addRow("ADD_TAIL", B, 68);
    addRow("TERM", E, 69);
    addRow("TERM_TAIL", starOnly, 70);
    addRow("TERM_TAIL", slashOnly, 71);
    addRow("TERM_TAIL", Cset, 72);
    addRow("UNARY", minusOnly, 73);
    addRow("UNARY", {"not"}, 74);
    addRow("UNARY", O, 75);
    addRow("ATOM", idOnly, 76);
    addRow("ATOM", intLitOnly, 77);
    addRow("ATOM", charLitOnly, 78);
    addRow("ATOM", lparOnly, 79);
}

static PNode* parseTokens(vector<Token>& tokens, string& error, int& errLine, int& errCol) {
    initGrammar();
    PNode* root = new PNode("PROGRAM");
    vector<pair<string, PNode*> > stack;
    stack.push_back(make_pair("$", (PNode*)NULL));
    stack.push_back(make_pair("PROGRAM", root));
    int pos = 0;
    int n = (int)tokens.size();
    while (!stack.empty()) {
        string X = stack.back().first;
        PNode* nx = stack.back().second;
        stack.pop_back();
        string a = (pos < n) ? tokens[pos].kind : "$";
        if (X == "$") {
            if (a == "$") return root;
            error = "unexpected token '" + tokens[pos].lexeme + "'";
            errLine = tokens[pos].line;
            errCol = tokens[pos].column;
            return NULL;
        }
        if (NONTERMS.find(X) == NONTERMS.end()) {
            if (a == X) {
                nx->lex = tokens[pos].lexeme;
                nx->line = tokens[pos].line;
                pos++;
                continue;
            }
            error = "unexpected token '" + tokens[pos].lexeme + "'";
            errLine = tokens[pos].line;
            errCol = tokens[pos].column;
            return NULL;
        }
        map<pair<string, string>, int>::iterator it = M.find(make_pair(X, a));
        if (it == M.end()) {
            error = "unexpected token '" + tokens[pos].lexeme + "'";
            errLine = tokens[pos].line;
            errCol = tokens[pos].column;
            return NULL;
        }
        vector<string>& rhs = RHS[it->second - 1];
        if (rhs.empty()) {
            PNode* eps = new PNode("EPS");
            eps->line = (pos < n) ? tokens[pos].line : (n > 0 ? tokens[n - 1].line : 0);
            nx->prod = it->second;
            nx->kids.push_back(eps);
            continue;
        }
        vector<PNode*> children;
        for (int j = 0; j < (int)rhs.size(); j++) {
            PNode* child = new PNode(rhs[j]);
            child->line = (pos < n) ? tokens[pos].line : (n > 0 ? tokens[n - 1].line : 0);
            children.push_back(child);
        }
        nx->prod = it->second;
        nx->kids = children;
        for (int j = (int)rhs.size() - 1; j >= 0; j--) {
            stack.push_back(make_pair(rhs[j], children[j]));
        }
    }
    return NULL;
}

static void printPTreeTo(ostream& out, PNode* p, int depth) {
    for (int i = 0; i < depth; i++) out << "  ";
    if (p->sym == "EPS") {
        out << "EPS" << endl;
        return;
    }
    if (NONTERMS.find(p->sym) != NONTERMS.end()) {
        out << p->sym << " [prod " << p->prod << "]" << endl;
        for (int i = 0; i < (int)p->kids.size(); i++) {
            printPTreeTo(out, p->kids[i], depth + 1);
        }
        return;
    }
    out << p->sym;
    if (!p->lex.empty()) out << " \"" << p->lex << "\"";
    out << endl;
}

static void printPTree(PNode* p) {
    printPTreeTo(cout, p, 0);
}

static string convType(PNode* p) {
    return p->kids[0]->sym;
}

static Node* convBlock(PNode* p);
static Node* convEx(PNode* p);
static Node* convSt(PNode* p);

static Node* convRef(PNode* p) {
    string name = p->kids[0]->lex;
    if (p->kids[1]->kids[0]->sym == "EPS") {
        Node* n = new Node("Var", name);
        n->line = p->kids[0]->line;
        return n;
    }
    Node* n = new Node("Member", name);
    n->type = p->kids[1]->kids[1]->lex;
    n->line = p->kids[0]->line;
    return n;
}

static vector<Node*> convSlist(PNode* p) {
    vector<Node*> out;
    while (p->kids[0]->sym != "EPS") {
        out.push_back(convSt(p->kids[0]));
        p = p->kids[1];
    }
    return out;
}

static vector<Node*> convFields(PNode* p) {
    vector<Node*> out;
    while (p->kids[0]->sym != "EPS") {
        Node* f = new Node("Field", p->kids[0]->kids[1]->lex);
        f->type = convType(p->kids[0]->kids[0]);
        f->line = p->kids[0]->kids[1]->line;
        out.push_back(f);
        p = p->kids[1];
    }
    return out;
}

static Node* convClass(PNode* p) {
    Node* c = new Node("Class", p->kids[1]->lex);
    c->line = p->kids[1]->line;
    PNode* base = p->kids[2];
    if (base->kids[0]->sym != "EPS") c->type = base->kids[1]->lex;
    c->kids = convFields(p->kids[4]);
    return c;
}

static vector<Node*> convClasses(PNode* p) {
    vector<Node*> out;
    while (p->kids[0]->sym != "EPS") {
        out.push_back(convClass(p->kids[0]));
        p = p->kids[1];
    }
    return out;
}

static Node* convAtom(PNode* p) {
    PNode* a = p->kids[0];
    if (a->sym == "REF") return convRef(a);
    if (a->sym == "INT_LIT") {
        Node* n = new Node("Int", a->lex);
        n->line = a->line;
        return n;
    }
    if (a->sym == "CHAR_LIT") {
        Node* n = new Node("Char", a->lex);
        n->line = a->line;
        return n;
    }
    return convEx(p->kids[1]);
}

static Node* convUnary(PNode* p) {
    if (p->kids[0]->sym == "-") {
        Node* n = new Node("Unary", "-");
        n->line = p->kids[0]->line;
        n->kids.push_back(convUnary(p->kids[1]));
        return n;
    }
    if (p->kids[0]->sym == "not") {
        Node* n = new Node("Unary", "not");
        n->line = p->kids[0]->line;
        n->kids.push_back(convUnary(p->kids[1]));
        return n;
    }
    return convAtom(p->kids[0]);
}

static Node* convTerm(PNode* p) {
    Node* n = convUnary(p->kids[0]);
    PNode* tail = p->kids[1];
    while (tail->kids[0]->sym != "EPS") {
        Node* b = new Node("Binary", tail->kids[0]->sym);
        b->line = tail->kids[0]->line;
        b->kids.push_back(n);
        b->kids.push_back(convUnary(tail->kids[1]));
        n = b;
        tail = tail->kids[2];
    }
    return n;
}

static Node* convAdd(PNode* p) {
    Node* n = convTerm(p->kids[0]);
    PNode* tail = p->kids[1];
    while (tail->kids[0]->sym != "EPS") {
        Node* b = new Node("Binary", tail->kids[0]->sym);
        b->line = tail->kids[0]->line;
        b->kids.push_back(n);
        b->kids.push_back(convTerm(tail->kids[1]));
        n = b;
        tail = tail->kids[2];
    }
    return n;
}

static Node* convRelExpr(PNode* p) {
    Node* n = convAdd(p->kids[0]);
    PNode* tail = p->kids[1];
    if (tail->kids[0]->sym != "EPS") {
        Node* b = new Node("Binary", tail->kids[0]->kids[0]->sym);
        b->line = tail->kids[0]->kids[0]->line;
        b->kids.push_back(n);
        b->kids.push_back(convAdd(tail->kids[1]));
        n = b;
    }
    return n;
}

static Node* convAndExpr(PNode* p) {
    Node* n = convRelExpr(p->kids[0]);
    PNode* tail = p->kids[1];
    while (tail->kids[0]->sym != "EPS") {
        Node* b = new Node("Binary", "and");
        b->line = tail->kids[0]->line;
        b->kids.push_back(n);
        b->kids.push_back(convRelExpr(tail->kids[1]));
        n = b;
        tail = tail->kids[2];
    }
    return n;
}

static Node* convEx(PNode* p) {
    Node* n = convAndExpr(p->kids[0]);
    PNode* tail = p->kids[1];
    while (tail->kids[0]->sym != "EPS") {
        Node* b = new Node("Binary", "or");
        b->line = tail->kids[0]->line;
        b->kids.push_back(n);
        b->kids.push_back(convAndExpr(tail->kids[1]));
        n = b;
        tail = tail->kids[2];
    }
    return n;
}

static Node* convSt(PNode* p) {
    PNode* s = p->kids[0];
    if (s->sym == "DS") {
        Node* d = new Node("Decl", s->kids[1]->lex);
        d->type = convType(s->kids[0]);
        d->line = s->kids[1]->line;
        return d;
    }
    if (s->sym == "OD") {
        Node* o = new Node("ObjectDecl", s->kids[2]->lex);
        o->type = s->kids[1]->lex;
        o->line = s->kids[2]->line;
        return o;
    }
    if (s->sym == "AS") {
        Node* a = new Node("Assign");
        a->line = s->kids[0]->kids[0]->line;
        a->kids.push_back(convRef(s->kids[0]));
        a->kids.push_back(convEx(s->kids[2]));
        return a;
    }
    if (s->sym == "WS") {
        Node* w = new Node("While");
        w->line = s->kids[0]->line;
        w->kids.push_back(convEx(s->kids[2]));
        w->kids.push_back(convBlock(s->kids[4]));
        return w;
    }
    if (s->sym == "FS") {
        Node* f = new Node("For");
        f->line = s->kids[0]->line;
        Node* init = new Node("Assign");
        init->kids.push_back(convRef(s->kids[2]->kids[0]));
        init->kids.push_back(convEx(s->kids[2]->kids[2]));
        Node* update = new Node("Assign");
        update->kids.push_back(convRef(s->kids[6]->kids[0]));
        update->kids.push_back(convEx(s->kids[6]->kids[2]));
        f->kids.push_back(init);
        f->kids.push_back(convEx(s->kids[4]));
        f->kids.push_back(update);
        f->kids.push_back(convBlock(s->kids[8]));
        return f;
    }
    if (s->sym == "IS") {
        Node* ifn = new Node("If");
        ifn->line = s->kids[0]->line;
        Node* br = new Node("Branch");
        br->kids.push_back(convEx(s->kids[2]));
        br->kids.push_back(convBlock(s->kids[4]));
        ifn->kids.push_back(br);
        PNode* it = s->kids[5];
        Node* elseB = NULL;
        while (it->kids[0]->sym != "EPS") {
            if (it->kids[0]->sym == "wrna") {
                Node* b2 = new Node("Branch");
                b2->kids.push_back(convEx(it->kids[2]));
                b2->kids.push_back(convBlock(it->kids[4]));
                ifn->kids.push_back(b2);
                it = it->kids[5];
            }
            else {
                elseB = convBlock(it->kids[1]);
                break;
            }
        }
        if (elseB != NULL) ifn->kids.push_back(elseB);
        return ifn;
    }
    if (s->sym == "SW") {
        Node* sw = new Node("Switch");
        sw->line = s->kids[0]->line;
        sw->kids.push_back(convEx(s->kids[2]));
        PNode* cases = s->kids[5];
        while (cases->kids[0]->sym != "EPS") {
            PNode* c = cases->kids[0];
            Node* cn = new Node("Case");
            cn->line = c->kids[0]->line;
            Node* val = new Node("Int", c->kids[1]->lex);
            val->line = c->kids[1]->line;
            cn->kids.push_back(val);
            cn->kids.push_back(convBlock(c->kids[3]));
            sw->kids.push_back(cn);
            cases = cases->kids[1];
        }
        PNode* dopt = s->kids[6];
        if (dopt->kids[0]->sym != "EPS") {
            sw->kids.push_back(convBlock(dopt->kids[2]));
        }
        return sw;
    }
    if (s->sym == "BS") {
        Node* b = new Node("Break");
        b->line = s->kids[0]->line;
        return b;
    }
    if (s->sym == "CS") {
        Node* c = new Node("Continue");
        c->line = s->kids[0]->line;
        return c;
    }
    if (s->sym == "PS") {
        Node* pr = new Node("Print");
        pr->line = s->kids[0]->line;
        pr->kids.push_back(convEx(s->kids[2]));
        return pr;
    }
    return convBlock(s);
}

static Node* convBlock(PNode* p) {
    Node* b = new Node("Block");
    b->kids = convSlist(p->kids[1]);
    return b;
}

static Node* buildAst(PNode* root) {
    Node* prog = new Node("Program");
    vector<Node*> classes = convClasses(root->kids[0]);
    vector<Node*> stmts = convSlist(root->kids[1]);
    for (int i = 0; i < (int)classes.size(); i++) prog->kids.push_back(classes[i]);
    for (int i = 0; i < (int)stmts.size(); i++) prog->kids.push_back(stmts[i]);
    return prog;
}

static void printAstTo(ostream& out, Node* n, int depth) {
    for (int i = 0; i < depth; i++) out << "  ";
    out << n->kind;
    if (n->kind == "Field" || n->kind == "Decl") {
        out << " " << n->text << " : " << n->type;
    }
    else if (n->kind == "ObjectDecl") {
        out << " " << n->text << " : " << n->type;
    }
    else if (n->kind == "Class") {
        out << " " << n->text;
        if (n->type != "") out << " extends " << n->type;
    }
    else if (n->kind == "Member") {
        out << " " << n->text << "." << n->type;
    }
    else if (n->text != "") {
        out << " " << n->text;
    }
    out << endl;
    for (int i = 0; i < (int)n->kids.size(); i++) {
        printAstTo(out, n->kids[i], depth + 1);
    }
}

static void printAst(Node* n, int depth) {
    printAstTo(cout, n, depth);
}

#endif
