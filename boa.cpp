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
#include <unistd.h>
#include <termios.h>

using namespace std;

#define GREEN "\033[32m"
#define YELLOW "\033[33m"
#define RED "\033[31m"
#define RESET "\033[0m"

map<string, string> vars;
map<string, vector<string>> functions;
map<string, string> aliases;
bool snake_imported = false;
bool time_imported = false;
bool window_allowed = false; 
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

string to_lower(string str) {
    transform(str.begin(), str.end(), str.begin(), ::tolower);
    return str;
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

// Низкоуровневый ввод без скролла терминала
string mac_terminal_input() {
    string input = "";
    struct termios oldt, newt;
    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    // Включаем режим raw ввода и отключаем системное эхо, чтобы контролировать вывод
    newt.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);

    char ch;
    while (true) {
        ch = getchar();
        if (ch == '\n' || ch == '\r') {
            cout << endl;
            break;
        } else if (ch == 127 || ch == 8) { 
            if (!input.empty()) {
                input.pop_back();
                cout << "\b \b" << flush;
            }
        } else if (ch >= 32 && ch < 127) {
            input += ch;
            cout << ch << flush; 
        }
    }
    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    return input;
}

// Функция для полной блокировки мусора из терминала во время работы SFML графики
void set_terminal_graphic_mode(bool start) {
    struct termios t;
    tcgetattr(STDIN_FILENO, &t);
    if (start) {
        t.c_lflag &= ~ECHO; // Отключаем эхо терминала полностью, пока рисуем
    } else {
        t.c_lflag |= ECHO;  // Возвращаем обратно
    }
    tcsetattr(STDIN_FILENO, TCSANOW, &t);
}

void refresh_window() {
    if (!drawWin) return;
    while (const std::optional e = drawWin->pollEvent()) {
        if (e->is<sf::Event::Closed>()) {
            drawWin->close();
            return;
        }
    }
    drawWin->clear(sf::Color(20, 20, 20));
    if (!lines_vec.empty()) {
        drawWin->draw(lines_vec.data(), lines_vec.size(), sf::PrimitiveType::Lines);
    }
    turtle.setFillColor(currentColor);
    drawWin->draw(turtle);
    drawWin->display();
}

void handle_draw(string cmd, float val) {
    if (!snake_imported || !window_allowed) return;
    if (!drawWin) {
        drawWin = new sf::RenderWindow(sf::VideoMode({800, 600}), "Boa Graphics");
        turtle.setOrigin({7.5f, 7.5f}); 
        turtle.setPosition({400, 300}); 
        angle = 0;
        lines_vec.clear();
    }
    
    // Защищаем терминал от улетания вниз во время анимации шага
    set_terminal_graphic_mode(true);
    
    cmd = to_lower(cmd);
    if (cmd == "forward") {
        float rad = angle * 3.14159f / 180.0f;
        float dist = 0;
        while (dist < val) {
            sf::Vector2f start = turtle.getPosition();
            sf::Vector2f next = { start.x + 2.0f * cos(rad), start.y + 2.0f * sin(rad) };
            lines_vec.push_back(sf::Vertex{start, currentColor});
            lines_vec.push_back(sf::Vertex{next, currentColor});
            turtle.setPosition(next); 
            dist += 2.0f;
            
            refresh_window();
            sf::sleep(sf::milliseconds(8)); 
        }
    } else if (cmd == "right") {
        angle += val;
        refresh_window();
    } else if (cmd == "left") {
        angle -= val;
        refresh_window();
    }
    
    set_terminal_graphic_mode(false); // Освобождаем терминал
}

void run_line(string line) {
    line = trim(line);
    if (line.empty() || line == "#") return;
    
    string lower_line = to_lower(line);
    if (lower_line.find("from snake import") == 0) { snake_imported = true; return; }
    if (lower_line.find("from time import") == 0) { time_imported = true; return; }
    
    if (line.find("open(New Boa Window)") == 0) {
        window_allowed = true;
        return;
    }

    if (line.find("Box.push(") == 0) {
        size_t s = line.find("(") + 1, c = line.find(","), e = line.find_last_of(")");
        string f = trim(line.substr(s, c-s)); f.erase(remove(f.begin(), f.end(), '\''), f.end());
        string d = calculate(trim(line.substr(c+1, e-c-1)));
        ofstream out(f); out << d; out.close(); return;
    }

    if (lower_line.find("wait(") == 0) {
        if (!time_imported) return;
        size_t open = line.find("(");
        size_t close = line.find_last_of(")");
        string expr = line.substr(open + 1, close - open - 1);
        float seconds = stof(calculate(expr));
        sf::sleep(sf::seconds(seconds));
        return;
    }

    if (lower_line.find("snake.") == 0) {
        if (!window_allowed) return; 
        size_t open = line.find("(");
        string cmd = line.substr(6, open - 6);
        string check_cmd = to_lower(trim(cmd));
        if (aliases.count(check_cmd)) check_cmd = aliases[check_cmd];
        float v = stof(calculate(line.substr(open + 1, line.find_last_of(")") - open - 1)));
        handle_draw(check_cmd, v); return;
    }

    if (line.back() == ')' && line.find("(") != string::npos && line.find("=") == string::npos && lower_line.find("write") != 0 && lower_line.find("wait") != 0) {
        string fn = trim(line.substr(0, line.find("(")));
        if (functions.count(fn)) { for (string l : functions[fn]) run_line(l); return; }
    }

    if (lower_line.find("write(") == 0) {
        string m = line.substr(6, line.find_last_of(")") - 6);
        if (m.front() == '\'' || m.front() == '\"') cout << GREEN << m.substr(1, m.length()-2) << RESET << endl;
        else cout << GREEN << calculate(m) << RESET << endl;
    } 
    else if (lower_line.find("ask(") != string::npos) {
        string var = trim(line.substr(0, line.find("=")));
        string p = line.substr(line.find("ask(")+4); p = p.substr(1, p.find_last_of(")")-2);
        
        cout << YELLOW << p << " " << RESET << flush;
        string in = mac_terminal_input();
        vars[var] = in;
    }
    else if (line.find("=") != string::npos) {
        string n = trim(line.substr(0, line.find("=")));
        string v = trim(line.substr(line.find("=")+1));
        string check_v = to_lower(v);
        if (check_v == "forward" || check_v == "right" || check_v == "left") aliases[n] = check_v;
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
        
        string lower_cur = to_lower(cur);
        
        if (lower_cur.find("def ") == 0) {
            string n = trim(cur.substr(4, cur.find("(") - 4));
            vector<string> b; int j = i + 1;
            while (j < (int)lines.size() && (lines[j].find("    ") == 0 || lines[j].find("\t") == 0)) b.push_back(lines[j++]);
            functions[n] = b; i = j - 1;
        } 
        else if (lower_cur.find("repeat ") == 0) {
            int t = stoi(trim(calculate(cur.substr(7, cur.find(":") - 7))));
            vector<string> b; int j = i + 1;
            while (j < (int)lines.size() && (lines[j].find("    ") == 0 || lines[j].find("\t") == 0)) b.push_back(lines[j++]);
            for (int k = 0; k < t; k++) for (string bl : b) run_line(bl);
            i = j - 1;
        } 
        else if (lower_cur.find("while ") == 0) {
            string condition = trim(cur.substr(6, cur.find(":") - 6));
            vector<string> b; int j = i + 1;
            while (j < (int)lines.size() && (lines[j].find("    ") == 0 || lines[j].find("\t") == 0)) b.push_back(lines[j++]);
            
            while (calculate(condition) == "1") {
                for (string bl : b) run_line(bl);
            }
            i = j - 1;
        } 
        else if (lower_cur.find("for ") == 0) {
            size_t in_pos = cur.find(" в ");
            if (in_pos != string::npos) {
                string var_name = trim(cur.substr(4, in_pos - 4));
                string range_part = trim(cur.substr(in_pos + 4, cur.find(":") - (in_pos + 4)));
                size_t dots = range_part.find("..");
                
                if (dots != string::npos) {
                    int start_val = stoi(calculate(range_part.substr(0, dots)));
                    int end_val = stoi(calculate(range_part.substr(dots + 2)));
                    
                    vector<string> b; int j = i + 1;
                    while (j < (int)lines.size() && (lines[j].find("    ") == 0 || lines[j].find("\t") == 0)) b.push_back(lines[j++]);
                    
                    for (int v = start_val; v <= end_val; v++) {
                        vars[var_name] = to_string(v);
                        for (string bl : b) run_line(bl);
                    }
                    i = j - 1;
                }
            }
        } 
        else {
            run_line(lines[i]);
        }
    }
    
    if (drawWin && drawWin->isOpen()) {
        while (drawWin->isOpen()) {
            while (const std::optional e = drawWin->pollEvent()) if (e->is<sf::Event::Closed>()) drawWin->close();
        }
    }
    return 0;
