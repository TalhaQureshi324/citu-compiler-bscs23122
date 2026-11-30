#include "semantic.h"
#include <cstdio>

static vector<string> quadOp, quadA1, quadA2, quadRes;
static int tempCount = 0, labelCount = 0;

static void emit(const string& op, const string& a1, const string& a2, const string& res) {
    quadOp.push_back(op);
    quadA1.push_back(a1);
    quadA2.push_back(a2);
    quadRes.push_back(res);
}

static string sym(int id) {
    return "s" + to_string(id);
}

static string pad(const string& s, int w) {
    string r = s + ' ';
    while ((int)r.length() < w) r += ' ';
    return r;
}

static string newTemp(const string& type) {
    int t = tempCount++;
    emit("TEMP", type, "-", "t" + to_string(t));
    return "t" + to_string(t);
}

static string newLabel() {
    return "L" + to_string(labelCount++);
}

struct LoopCtx {
    string breakLabel, continueLabel;
};
static vector<LoopCtx> ctxStack;

static string genExpr(Node* n);
static void genStmt(Node* n);

static void genBlock(Node* block) {
    for (int i = 0; i < (int)block->kids.size(); i++) {
        genStmt(block->kids[i]);
    }
}

static void genAssign(Node* n) {
    string v = genExpr(n->kids[1]);
    emit("MOV", v, "-", sym(n->kids[0]->symbolId));
}

static string genExpr(Node* n) {
    if (n->kind == "Int") return "#" + n->text;
    if (n->kind == "Char") return "#c" + to_string(charCode(n->text));
    if (n->kind == "Var" || n->kind == "Member") return sym(n->symbolId);
    if (n->kind == "Unary") {
        string a = genExpr(n->kids[0]);
        string t = newTemp(n->text == "-" ? "integer" : "bool");
        emit(n->text == "-" ? "NEG" : "NOT", a, "-", t);
        return t;
    }
    if (n->kind == "Binary") {
        string op = n->text;
        if (op == "and" || op == "or") {
            string t = newTemp("bool");
            string shortL = newLabel();
            string endL = newLabel();
            string a = genExpr(n->kids[0]);
            emit(op == "and" ? "JZ" : "JNZ", a, "-", shortL);
            string b = genExpr(n->kids[1]);
            emit(op == "and" ? "JZ" : "JNZ", b, "-", shortL);
            emit("MOV", op == "and" ? "#b1" : "#b0", "-", t);
            emit("JMP", "-", "-", endL);
            emit("LABEL", "-", "-", shortL);
            emit("MOV", op == "and" ? "#b0" : "#b1", "-", t);
            emit("LABEL", "-", "-", endL);
            return t;
        }
        string a = genExpr(n->kids[0]);
        string b = genExpr(n->kids[1]);
        bool arith = (op == "+" || op == "-" || op == "*" || op == "/");
        string t = newTemp(arith ? "integer" : "bool");
        string iop = "ADD";
        if (op == "-") iop = "SUB";
        else if (op == "*") iop = "MUL";
        else if (op == "/") iop = "DIV";
        else if (op == "=") iop = "EQ";
        else if (op == "!=") iop = "NE";
        else if (op == "<") iop = "LT";
        else if (op == "<=") iop = "LE";
        else if (op == ">") iop = "GT";
        else if (op == ">=") iop = "GE";
        emit(iop, a, b, t);
        return t;
    }
    return "-";
}

static void genStmt(Node* n) {
    if (n->kind == "Decl") {
        emit("DECL", "-", "-", sym(n->symbolId));
    }
    else if (n->kind == "ObjectDecl") {
        vector<int>& fids = objectFieldSyms[n->symbolId];
        for (int i = 0; i < (int)fids.size(); i++) {
            emit("DECL", "-", "-", sym(fids[i]));
        }
    }
    else if (n->kind == "Assign") {
        genAssign(n);
    }
    else if (n->kind == "While") {
        string testL = newLabel();
        string endL = newLabel();
        emit("LABEL", "-", "-", testL);
        string c = genExpr(n->kids[0]);
        emit("JZ", c, "-", endL);
        ctxStack.push_back((LoopCtx){endL, testL});
        genBlock(n->kids[1]);
        ctxStack.pop_back();
        emit("JMP", "-", "-", testL);
        emit("LABEL", "-", "-", endL);
    }
    else if (n->kind == "For") {
        genAssign(n->kids[0]);
        string testL = newLabel();
        string updL = newLabel();
        string endL = newLabel();
        emit("LABEL", "-", "-", testL);
        string c = genExpr(n->kids[1]);
        emit("JZ", c, "-", endL);
        ctxStack.push_back((LoopCtx){endL, updL});
        genBlock(n->kids[3]);
        ctxStack.pop_back();
        emit("LABEL", "-", "-", updL);
        genAssign(n->kids[2]);
        emit("JMP", "-", "-", testL);
        emit("LABEL", "-", "-", endL);
    }
    else if (n->kind == "If") {
        vector<Node*> branches;
        Node* elseB = NULL;
        for (int i = 0; i < (int)n->kids.size(); i++) {
            Node* k = n->kids[i];
            if (k->kind == "Branch") branches.push_back(k);
            else elseB = k;
        }
        string endL = newLabel();
        for (int i = 0; i < (int)branches.size(); i++) {
            string nextL = newLabel();
            string c = genExpr(branches[i]->kids[0]);
            emit("JZ", c, "-", nextL);
            genBlock(branches[i]->kids[1]);
            emit("JMP", "-", "-", endL);
            emit("LABEL", "-", "-", nextL);
        }
        if (elseB != NULL) genBlock(elseB);
        emit("LABEL", "-", "-", endL);
    }
    else if (n->kind == "Switch") {
        string selOperand = genExpr(n->kids[0]);
        string selT = newTemp("integer");
        emit("MOV", selOperand, "-", selT);
        string cmpT = newTemp("bool");
        string endL = newLabel();
        ctxStack.push_back((LoopCtx){endL, ""});
        vector<pair<string, Node*> > caseList;
        Node* defB = NULL;
        for (int i = 1; i < (int)n->kids.size(); i++) {
            Node* k = n->kids[i];
            if (k->kind == "Case") caseList.push_back(make_pair(newLabel(), k));
            else defB = k;
        }
        for (int i = 0; i < (int)caseList.size(); i++) {
            emit("EQ", selT, "#" + caseList[i].second->kids[0]->text, cmpT);
            emit("JNZ", cmpT, "-", caseList[i].first);
        }
        if (defB != NULL) genBlock(defB);
        emit("JMP", "-", "-", endL);
        for (int i = 0; i < (int)caseList.size(); i++) {
            emit("LABEL", "-", "-", caseList[i].first);
            genBlock(caseList[i].second->kids[1]);
            emit("JMP", "-", "-", endL);
        }
        emit("LABEL", "-", "-", endL);
        ctxStack.pop_back();
    }
    else if (n->kind == "Break") {
        emit("JMP", "-", "-", ctxStack.back().breakLabel);
    }
    else if (n->kind == "Continue") {
        for (int i = (int)ctxStack.size() - 1; i >= 0; i--) {
            if (ctxStack[i].continueLabel != "") {
                emit("JMP", "-", "-", ctxStack[i].continueLabel);
                break;
            }
        }
    }
    else if (n->kind == "Print") {
        string v = genExpr(n->kids[0]);
        emit("PRINT", v, "-", "-");
    }
    else if (n->kind == "Block") {
        genBlock(n);
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cout << "usage: codegen <program.citu> [ir.tsv]" << endl;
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
        cout << "Lexical analysis failed, no code generated." << endl;
        return 1;
    }
    string error;
    int errLine = 0, errCol = 0;
    PNode* root = parseTokens(tokens, error, errLine, errCol);
    if (root == NULL) {
        cout << "Syntax error at line " << errLine << ", column " << errCol << ": " << error << endl;
        cout << "Parsing failed, no code generated." << endl;
        return 1;
    }
    Node* ast = buildAst(root);
    runFrontEnd(ast);
    if (!diags.empty()) {
        for (int i = 0; i < (int)diags.size(); i++) {
            cout << diags[i] << endl;
        }
        cout << "Semantic analysis failed with " << diags.size() << " error(s), no code generated." << endl;
        return 1;
    }
    for (int i = 0; i < (int)ast->kids.size(); i++) {
        Node* k = ast->kids[i];
        if (k->kind != "Class") genStmt(k);
    }
    emit("HALT", "-", "-", "-");
    cout << "op       arg1     arg2     result" << endl;
    for (int i = 0; i < (int)quadOp.size(); i++) {
        cout << pad(quadOp[i], 8) << pad(quadA1[i], 9) << pad(quadA2[i], 9) << quadRes[i] << endl;
    }
    cout << endl;
    cout << "Code generation completed: " << quadOp.size() << " quadruples." << endl;
    if (argc >= 3) {
        ofstream out(argv[2]);
        if (!out) {
            cout << "Could not create output file: " << argv[2] << endl;
            return 1;
        }
        out << "op\targ1\targ2\tresult" << endl;
        for (int i = 0; i < (int)quadOp.size(); i++) {
            out << quadOp[i] << "\t" << quadA1[i] << "\t" << quadA2[i] << "\t" << quadRes[i] << endl;
        }
        cout << "TAC written to " << argv[2] << endl;
    }
    return 0;
}
