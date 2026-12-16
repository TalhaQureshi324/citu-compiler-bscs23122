#include "semantic.h"
#include <cstdio>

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
    runFrontEnd(ast);
    printSymbols();
    printClasses();
    cout << endl;
    string outName = (argc >= 3) ? argv[2] : "symbols.tsv";
    ofstream symFile(outName);
    if (!symFile) {
        cout << "Could not create output file: " << outName << endl;
        return 1;
    }
    symFile << "symbolId\tname\tkind\ttype\tscopeId\townerId\tslot\tline" << endl;
    for (int i = 0; i < (int)symbols.size(); i++) {
        Sym s = symbols[i];
        string slot = (s.slot == -1) ? "-" : to_string(s.slot);
        symFile << "s" << s.id << "\t" << s.name << "\t" << s.kind << "\t" << s.type << "\t" << s.scope << "\t" << s.owner << "\t" << slot << "\t" << s.line << endl;
    }
    cout << "Symbol table written to " << outName << endl;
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
