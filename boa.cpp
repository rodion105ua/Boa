#include <iostream>
#include <fstream>
#include <string>
#include <map>
#include <vector>
#include <SFML/Graphics.hpp>
#include <optional>
#include <cmath>
#include <algorithm>
#include <sstream>
#include <ctime>

using namespace std;

#define GREEN "\033[32m"
#define YELLOW "\033[33m"
#define RED "\033[31m"
#define RESET "\033[0m"

map<string, string> vars;
map<string, vector<string>> functions;
map<string, string> aliases;
bool snake_imported = false;
sf::Color currentColor = sf::Color::Green;
sf::RenderWindow* drawWin = nullptr;
sf::RectangleShape turtle({15.0f, 15.0f});
vector<sf::Vertex> lines_vec;
float angle = 0;

string trim(const string& str) {
    size_t first = str.find_first_not_of(" \t\r\n");
    if (first == string::npos) return "";
    size_t last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, (last - first + 1));
}

string format_num(double d) {
    string s = to_string(d);
    if (s.find('.') != string::npos) {
        s.erase(s.find_last_not_of('0') + 1, string::npos);
        if (s.back() == '.') s.pop_back();
    }
    return s;
}

string calculate(string expr) {
    expr = trim(expr);
    for (auto const& [name, val] : vars) {
        size_t pos = 0;
        while ((pos = expr.find(name, pos)) != string::npos) {
            bool left = (pos == 0 || !isalnum(expr[pos - 1]));
            bool right = (pos + name.length() == expr.length() || !isalnum(expr[pos + name.length()]));
            if (left && right) { expr.replace(pos, name.length(), val); pos += val.length(); }
            else pos += name.length();
        }
    }
    if (expr.find("==") != string::npos) {
        size_t p = expr.find("==");
        return (calculate(expr.substr(0, p)) == calculate(expr.substr(p + 2))) ? "1" : "0";
    }
    stringstream ss(expr); double a, b; char op;
    if (ss >> a >> op >> b) {
        if (op == '+') return format_num(a + b);
        if (op == '-') return format_num(a - b);
        if (op == '*') return format_num(a * b);
        if (op == '/') return b != 0 ? format_num(a / b) : "0";
    }
    return expr;
}

void run_line(string line);

void handle_draw(string cmd, float val) {
    if (!snake_imported) return;
    if (!drawWin) {
        drawWin = new sf::RenderWindow(sf::VideoMode({800, 600}), "Boa Graphics");
        turtle.setOrigin({7.5f, 7.5f}); turtle.setPosition({400, 300});
    }
    if (cmd == "forward") {
        float rad = angle * 3.14159f / 180.0f;
        float dist = 0;
        while (dist < val) {
            sf::Vector2f start = turtle.getPosition();
            sf::Vector2f next = { start.x + 2.0f * cos(rad), start.y + 2.0f * sin(rad) };
            lines_vec.push_back(sf::Vertex{start, currentColor});
            lines_vec.push_back(sf::Vertex{next, currentColor});
            turtle.setPosition(next); dist += 2.0f;
            drawWin->clear(sf::Color(20,20,20));
            if (!lines_vec.empty()) drawWin->draw(lines_vec.data(), lines_vec.size(), sf::PrimitiveType::Lines);
            turtle.setFillColor(currentColor); drawWin->draw(turtle); drawWin->display();
            sf::sleep(sf::milliseconds(5));
        }
    } else if (cmd == "right") angle += val;
    else if (cmd == "left") angle -= val;
}

void run_line(string line) {
    line = trim(line);
    if (line.empty() || line == "#") return;
    if (line.find("from Snake import") == 0) { snake_imported = true; return; }
    
    if (line.find("Box.push(") == 0) {
        size_t s = line.find("(") + 1, c = line.find(","), e = line.find_last_of(")");
        string f = trim(line.substr(s, c-s)); f.erase(remove(f.begin(), f.end(), '\''), f.end());
        string d = calculate(trim(line.substr(c+1, e-c-1)));
        ofstream out(f); out << d; out.close(); return;
    }

    if (line.find("Snake.") == 0) {
        size_t open = line.find("(");
        string cmd = line.substr(6, open - 6);
        if (aliases.count(cmd)) cmd = aliases[cmd];
        float v = stof(line.substr(open + 1, line.find(")") - open - 1));
        handle_draw(cmd, v); return;
    }

    if (line.back() == ')' && line.find("(") != string::npos && line.find("=") == string::npos && line.find("write") != 0) {
        string fn = trim(line.substr(0, line.find("(")));
        if (functions.count(fn)) { for (string l : functions[fn]) run_line(l); return; }
    }

    if (line.find("write(") == 0) {
        string m = line.substr(6, line.find_last_of(")") - 6);
        if (m.front() == '\'' || m.front() == '\"') cout << GREEN << m.substr(1, m.length()-2) << RESET << endl;
        else cout << GREEN << calculate(m) << RESET << endl;
    } 
    else if (line.find("ask(") != string::npos) {
        string var = trim(line.substr(0, line.find("=")));
        string p = line.substr(line.find("ask(")+4); p = p.substr(1, p.find_last_of(")")-2);
        cout << YELLOW << p << " " << RESET; string in; getline(cin, in); vars[var] = in;
    }
    else if (line.find("=") != string::npos) {
        string n = trim(line.substr(0, line.find("=")));
        string v = trim(line.substr(line.find("=")+1));
        if (v == "forward" || v == "right") aliases[n] = v;
        else vars[n] = calculate(v);
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) return 1;
    ifstream file(argv[1]);
    if (!file.is_open()) return 1;
    vector<string> lines; string l;
    while (getline(file, l)) lines.push_back(l);

    for (int i = 0; i < (int)lines.size(); i++) {
        string cur = trim(lines[i]);
        if (cur.empty()) continue;
        if (cur.find("def ") == 0) {
            string n = trim(cur.substr(4, cur.find("(") - 4));
            vector<string> b; int j = i + 1;
            while (j < (int)lines.size() && (lines[j].find("    ") == 0 || lines[j].find("\t") == 0)) b.push_back(lines[j++]);
            functions[n] = b; i = j - 1;
        } else if (cur.find("repeat ") == 0) {
            int t = stoi(trim(cur.substr(7, cur.find(":") - 7)));
            vector<string> b; int j = i + 1;
            while (j < (int)lines.size() && (lines[j].find("    ") == 0 || lines[j].find("\t") == 0)) b.push_back(lines[j++]);
            for (int k = 0; k < t; k++) for (string bl : b) run_line(bl);
            i = j - 1;
        } else run_line(lines[i]);
    }
    if (drawWin && drawWin->isOpen()) {
        while (drawWin->isOpen()) {
            while (const std::optional e = drawWin->pollEvent()) if (e->is<sf::Event::Closed>()) drawWin->close();
        }
    }
    return 0;
}
