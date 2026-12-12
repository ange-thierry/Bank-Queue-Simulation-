/*
 * ==============================================================
 *   SECURE TRUST BANK - Bank Queue Simulation System
 *   Data Structures: queue (FIFO client service),
 *                    unordered_map (account lookup by phone),
 *                    vector (transaction history)
 * ==============================================================
 */
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <queue>
#include <vector>
#include <unordered_map>
#include <ctime>
#include <thread>
#include <chrono>
#include <limits>
#include <cctype>
#include <algorithm>

#ifdef _WIN32
    #include <windows.h>
    #include <conio.h>
    #include <io.h>
#else
    #include <termios.h>
    #include <unistd.h>
#endif

using namespace std;

// ==============================================================
//  DATA MODEL
// ==============================================================
struct Transaction {
    string date, type;
    double amount = 0, balanceAfter = 0;
};

struct Account {
    string firstName, lastName, gender, phoneNumber, password;
    double balance = 0, loanAmount = 0;
    vector<Transaction> transactions;
};

unordered_map<string, Account> accounts;
string loggedInUser = "";
queue<string> bankQueue;

const string DATA_FILE = "accounts.txt";
const string BANK_NAME = "SECURE TRUST BANK";
const string CURRENCY_CODE  = "RWF";

// ==============================================================
//  UI TOOLKIT  (ANSI colors + box drawing)
// ==============================================================
namespace ui {
    const string RESET   = "\033[0m";
    const string BOLD    = "\033[1m";
    const string DIM     = "\033[2m";
    const string RED     = "\033[91m";
    const string GREEN   = "\033[92m";
    const string YELLOW  = "\033[93m";
    const string BLUE    = "\033[94m";
    const string MAGENTA = "\033[95m";
    const string CYAN    = "\033[96m";
    const string WHITE   = "\033[97m";

    const int W = 62;              // inner width of every box
    const string FRAME = CYAN;     // border color

    void init() {
#ifdef _WIN32
        SetConsoleOutputCP(CP_UTF8);
        HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD mode = 0;
        if (GetConsoleMode(h, &mode))
            SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#endif
    }

    void clear() { cout << "\033[2J\033[H" << flush; }

    string repeat(const string &s, int n) {
        string r;
        for (int i = 0; i < n; i++) r += s;
        return r;
    }

    void top()    { cout << "  " << FRAME << "╔" << repeat("═", W) << "╗" << RESET << "\n"; }
    void divider(){ cout << "  " << FRAME << "╟" << repeat("─", W) << "╢" << RESET << "\n"; }
    void sep()    { cout << "  " << FRAME << "╠" << repeat("═", W) << "╣" << RESET << "\n"; }
    void bottom() { cout << "  " << FRAME << "╚" << repeat("═", W) << "╝" << RESET << "\n"; }

    // A line inside a box. `text` must be plain ASCII so padding is exact.
    void row(const string &text, const string &color = "", bool center = false) {
        int pad = W - 2 - (int)text.size();
        if (pad < 0) pad = 0;
        int left = center ? pad / 2 : 0;
        int right = pad - left;
        cout << "  " << FRAME << "║" << RESET << " " << string(left, ' ')
             << color << text << RESET << string(right, ' ') << " "
             << FRAME << "║" << RESET << "\n";
    }
    void blank() { row(""); }

    // Two columns: label on the left, value on the right.
    void kv(const string &label, const string &value, const string &valueColor = WHITE) {
        int pad = W - 2 - (int)label.size() - (int)value.size();
        if (pad < 1) pad = 1;
        cout << "  " << FRAME << "║" << RESET << " " << DIM << label << RESET
             << string(pad, ' ') << valueColor << BOLD << value << RESET << " "
             << FRAME << "║" << RESET << "\n";
    }

    void option(int n, const string &label) {
        ostringstream os;
        os << "   [" << n << "]  " << label;
        string s = os.str();
        int pad = W - 2 - (int)s.size();
        cout << "  " << FRAME << "║" << RESET << " "
             << "   " << YELLOW << BOLD << "[" << n << "]" << RESET
             << "  " << WHITE << label << RESET
             << string(pad > 0 ? pad : 0, ' ') << " " << FRAME << "║" << RESET << "\n";
    }

    string now(const char *fmt = "%Y-%m-%d %H:%M:%S") {
        time_t t = time(nullptr);
        char buf[64];
        strftime(buf, sizeof(buf), fmt, localtime(&t));
        return buf;
    }

    void banner(const string &subtitle) {
        clear();
        cout << "\n";
        top();
        row(BANK_NAME, BOLD + WHITE, true);
        row("Excellence in Banking  |  Queue Management System", DIM, true);
        sep();
        row(subtitle, BOLD + YELLOW, true);
        row(now("%A, %d %B %Y   %H:%M"), DIM, true);
        bottom();
        cout << "\n";
    }

    void success(const string &m) { cout << "\n  " << GREEN  << BOLD << "[ OK ] " << RESET << GREEN  << m << RESET << "\n"; }
    void error(const string &m)   { cout << "\n  " << RED    << BOLD << "[FAIL] " << RESET << RED    << m << RESET << "\n"; }
    void info(const string &m)    { cout << "\n  " << BLUE   << BOLD << "[INFO] " << RESET << BLUE   << m << RESET << "\n"; }
    void warn(const string &m)    { cout << "\n  " << YELLOW << BOLD << "[WARN] " << RESET << YELLOW << m << RESET << "\n"; }

    void prompt(const string &label) {
        cout << "  " << CYAN << "▸ " << RESET << WHITE << label << RESET << " : " << flush;
    }

    void pause() {
        cout << "\n  " << DIM << "Press ENTER to continue..." << RESET << flush;
        string dummy;
        getline(cin, dummy);
    }

    void sleepMs(int ms) { this_thread::sleep_for(chrono::milliseconds(ms)); }

    void progress(const string &label, int totalMs) {
        const int steps = 30;
        for (int i = 0; i <= steps; i++) {
            cout << "\r  " << DIM << label << RESET << " " << GREEN
                 << repeat("█", i) << RESET << DIM << repeat("░", steps - i) << RESET
                 << " " << setw(3) << (i * 100 / steps) << "%" << flush;
            sleepMs(totalMs / steps);
        }
        cout << "\n";
    }
}

// ==============================================================
//  HELPERS: formatting & validated input
// ==============================================================
string money(double v, bool withSign = false) {
    ostringstream os;
    os << fixed << setprecision(2) << (v < 0 ? -v : v);
    string s = os.str();
    size_t dot = s.find('.');
    string whole = s.substr(0, dot), frac = s.substr(dot);
    string grouped;
    int c = 0;
    for (int i = (int)whole.size() - 1; i >= 0; i--) {
        grouped = whole[i] + grouped;
        if (++c % 3 == 0 && i > 0) grouped = "," + grouped;
    }
    string sign = v < 0 ? "-" : (withSign ? "+" : "");
    return sign + grouped + frac;
}

string readLine(const string &label) {
    string s;
    while (true) {
        ui::prompt(label);
        if (!getline(cin, s)) exit(0);
        // trim
        size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
        s = (a == string::npos) ? "" : s.substr(a, b - a + 1);
        if (s.empty())                    { ui::error("This field cannot be empty."); continue; }
        if (s.find('|') != string::npos)  { ui::error("The character '|' is not allowed."); continue; }
        return s;
    }
}

double readAmount(const string &label) {
    while (true) {
        string s = readLine(label + " (" + CURRENCY_CODE + ")");
        try {
            size_t idx;
            double v = stod(s, &idx);
            if (idx == s.size() && v > 0) return v;
        } catch (...) {}
        ui::error("Please enter a valid positive amount.");
    }
}

int readChoice(int lo, int hi) {
    while (true) {
        string s = readLine("Select an option");
        if (s.size() == 1 && isdigit((unsigned char)s[0])) {
            int v = s[0] - '0';
            if (v >= lo && v <= hi) return v;
        }
        ui::error("Invalid choice. Enter a number from " + to_string(lo) + " to " + to_string(hi) + ".");
    }
}

// Masked password input: shows '*' for each character, supports backspace.
string getPassword(const string &label) {
    ui::prompt(label);
    string pw;
#ifdef _WIN32
    bool interactive = _isatty(_fileno(stdin));
#else
    bool interactive = isatty(STDIN_FILENO);
#endif
    if (!interactive) {                    // input is piped/redirected: no masking possible
        if (!getline(cin, pw)) exit(0);
        if (!pw.empty() && pw.back() == '\r') pw.pop_back();
        pw.erase(remove(pw.begin(), pw.end(), '|'), pw.end());
        cout << string(pw.size(), '*') << "\n";
        return pw;
    }
#ifdef _WIN32
    while (true) {
        int ch = _getch();
        if (ch == 3) exit(0);                                   // Ctrl+C
        if (ch == '\r' || ch == '\n') break;
        if (ch == 8) { if (!pw.empty()) { pw.pop_back(); cout << "\b \b" << flush; } }
        else if (ch == 0 || ch == 224) { _getch(); }          // skip arrow/function keys
        else if (isprint(ch) && ch != '|') { pw += (char)ch; cout << '*' << flush; }
    }
#else
    termios oldt, newt;
    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= ~(ECHO | ICANON);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);
    while (true) {
        int ch = getchar();
        if (ch == '\n' || ch == '\r' || ch == EOF) break;
        if (ch == 127 || ch == 8) { if (!pw.empty()) { pw.pop_back(); cout << "\b \b" << flush; } }
        else if (isprint(ch) && ch != '|') { pw += (char)ch; cout << '*' << flush; }
    }
    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
#endif
    cout << "\n";
    return pw;
}

void addTransaction(Account &acc, const string &type, double signedAmount) {
    acc.transactions.push_back({ ui::now("%Y-%m-%d %H:%M"), type, signedAmount, acc.balance });
}

// ==============================================================
//  PERSISTENCE  (plain text, one field per '|')
// ==============================================================
void saveAccounts() {
    ofstream file(DATA_FILE);
    file << fixed << setprecision(2);
    for (auto &p : accounts) {
        const Account &a = p.second;
        file << a.phoneNumber << '|' << a.firstName << '|' << a.lastName << '|'
             << a.gender << '|' << a.password << '|' << a.balance << '|'
             << a.loanAmount << '|' << a.transactions.size() << '\n';
        for (const auto &t : a.transactions)
            file << t.date << '|' << t.type << '|' << t.amount << '|' << t.balanceAfter << '\n';
    }
}

void loadAccounts() {
    ifstream file(DATA_FILE);
    string line;
    while (getline(file, line)) {
        if (line.empty()) continue;
        stringstream ss(line);
        Account a;
        string bal, loan, cnt;
        getline(ss, a.phoneNumber, '|'); getline(ss, a.firstName, '|');
        getline(ss, a.lastName, '|');    getline(ss, a.gender, '|');
        getline(ss, a.password, '|');    getline(ss, bal, '|');
        getline(ss, loan, '|');          getline(ss, cnt, '|');
        try {
            a.balance = stod(bal);
            a.loanAmount = stod(loan);
            int n = stoi(cnt);
            for (int i = 0; i < n && getline(file, line); i++) {
                stringstream ts(line);
                Transaction t;
                string amt, after;
                getline(ts, t.date, '|'); getline(ts, t.type, '|');
                getline(ts, amt, '|');    getline(ts, after, '|');
                t.amount = stod(amt);
                t.balanceAfter = stod(after);
                a.transactions.push_back(t);
            }
            accounts[a.phoneNumber] = a;
        } catch (...) { /* skip corrupt record */ }
    }
}

// ==============================================================
//  ACCOUNT MANAGEMENT
// ==============================================================
bool readYesNo(const string &label) {
    while (true) {
        string s = readLine(label + " (Y/N)");
        char c = (char)toupper((unsigned char)s[0]);
        if (c == 'Y') return true;
        if (c == 'N') return false;
        ui::error("Please answer Y or N.");
    }
}

string readGender(const string &label = "Gender (M/F)   ") {
    while (true) {
        string g = readLine(label);
        char c = (char)toupper((unsigned char)g[0]);
        if (c == 'M') return "Male";
        if (c == 'F') return "Female";
        ui::error("Please enter M (Male) or F (Female).");
    }
}

// Returns a valid phone number not used by another account, or "" if it is taken.
string readNewPhone(const string &label = "Phone Number   ") {
    while (true) {
        string p = readLine(label);
        bool digits = p.find_first_not_of("0123456789") == string::npos;
        if (!digits || p.size() < 7 || p.size() > 15) {
            ui::error("Phone number must contain 7-15 digits only.");
            continue;
        }
        if (accounts.count(p)) {
            ui::error("An account with this phone number already exists.");
            return "";
        }
        return p;
    }
}

string readNewPassword(const string &label = "Create Password") {
    while (true) {
        string pw = getPassword(label);
        if (pw.size() < 4) { ui::error("Password must be at least 4 characters."); continue; }
        if (getPassword("Confirm Password") != pw) { ui::error("Passwords do not match."); continue; }
        return pw;
    }
}

// Used by customers (self-registration) and by the admin (byAdmin = true).
void createAccount(bool byAdmin = false) {
    ui::banner(byAdmin ? "ADMIN  -  REGISTER NEW CLIENT" : "OPEN A NEW ACCOUNT");
    Account acc;
    acc.firstName = readLine("First Name     ");
    acc.lastName  = readLine("Last Name      ");
    acc.gender    = readGender();
    acc.phoneNumber = readNewPhone();
    if (acc.phoneNumber.empty()) { ui::pause(); return; }
    acc.password = readNewPassword(byAdmin ? "Client Password" : "Create Password");

    if (byAdmin && readYesNo("Add an opening deposit?")) {
        double amount = readAmount("Opening deposit");
        acc.balance = amount;
        addTransaction(acc, "Deposit", amount);
    }

    accounts[acc.phoneNumber] = acc;
    saveAccounts();

    cout << "\n";
    ui::top();
    ui::row(byAdmin ? "CLIENT REGISTERED SUCCESSFULLY" : "ACCOUNT CREATED SUCCESSFULLY", ui::GREEN + ui::BOLD, true);
    ui::divider();
    ui::kv("Account Holder", acc.firstName + " " + acc.lastName);
    ui::kv("Account Number", acc.phoneNumber);
    ui::kv("Opening Balance", CURRENCY_CODE + " " + money(acc.balance));
    ui::bottom();
    ui::pause();
}

bool login() {
    ui::banner("SECURE LOGIN");
    const int MAX_TRIES = 3;
    for (int attempt = 1; attempt <= MAX_TRIES; attempt++) {
        string phone = readLine("Phone Number");
        string pass  = getPassword("Password    ");
        auto it = accounts.find(phone);
        if (it != accounts.end() && it->second.password == pass) {
            loggedInUser = phone;
            ui::success("Welcome back, " + it->second.firstName + "!");
            ui::sleepMs(900);
            return true;
        }
        ui::error("Invalid phone number or password. (" + to_string(MAX_TRIES - attempt) + " attempt(s) left)");
        cout << "\n";
    }
    ui::warn("Too many failed attempts. Returning to the main menu.");
    ui::pause();
    return false;
}

// ==============================================================
//  BANKING OPERATIONS
// ==============================================================
void receipt(const string &title, const string &label, double amount, const Account &a) {
    cout << "\n";
    ui::top();
    ui::row(title, ui::GREEN + ui::BOLD, true);
    ui::divider();
    ui::kv("Date", ui::now());
    ui::kv(label, CURRENCY_CODE + " " + money(amount));
    ui::kv("Available Balance", CURRENCY_CODE + " " + money(a.balance), ui::GREEN);
    ui::kv("Outstanding Loan", CURRENCY_CODE + " " + money(a.loanAmount), a.loanAmount > 0 ? ui::YELLOW : ui::WHITE);
    ui::bottom();
}

void deposit() {
    if (loggedInUser.empty()) return;
    Account &a = accounts[loggedInUser];
    ui::banner("DEPOSIT FUNDS");
    double amount = readAmount("Deposit amount");
    a.balance += amount;
    addTransaction(a, "Deposit", amount);
    saveAccounts();
    receipt("DEPOSIT SUCCESSFUL", "Amount Deposited", amount, a);
    ui::pause();
}

void withdraw() {
    if (loggedInUser.empty()) return;
    Account &a = accounts[loggedInUser];
    ui::banner("WITHDRAW FUNDS");
    ui::info("Available balance: " + CURRENCY_CODE + " " + money(a.balance));
    cout << "\n";
    double amount = readAmount("Withdrawal amount");
    if (amount > a.balance) {
        ui::error("Insufficient funds. Your balance is " + CURRENCY_CODE + " " + money(a.balance) + ".");
        ui::pause();
        return;
    }
    a.balance -= amount;
    addTransaction(a, "Withdrawal", -amount);
    saveAccounts();
    receipt("WITHDRAWAL SUCCESSFUL", "Amount Withdrawn", amount, a);
    ui::pause();
}

void requestLoan() {
    if (loggedInUser.empty()) return;
    Account &a = accounts[loggedInUser];
    ui::banner("LOAN REQUEST");
    double amount = readAmount("Loan amount");
    a.loanAmount += amount;
    a.balance += amount;            // loan is credited to the account
    addTransaction(a, "Loan Credit", amount);
    saveAccounts();
    receipt("LOAN APPROVED & CREDITED", "Loan Amount", amount, a);
    ui::pause();
}

void payLoan() {
    if (loggedInUser.empty()) return;
    Account &a = accounts[loggedInUser];
    ui::banner("LOAN REPAYMENT");
    if (a.loanAmount <= 0) {
        ui::info("You have no outstanding loan. Great job!");
        ui::pause();
        return;
    }
    ui::info("Outstanding loan: " + CURRENCY_CODE + " " + money(a.loanAmount));
    cout << "\n";
    double amount = readAmount("Repayment amount");
    if (amount > a.loanAmount) {
        ui::error("Amount exceeds your outstanding loan of " + CURRENCY_CODE + " " + money(a.loanAmount) + ".");
    } else if (amount > a.balance) {
        ui::error("Insufficient balance to make this repayment.");
    } else {
        a.loanAmount -= amount;
        a.balance -= amount;
        addTransaction(a, "Loan Repaid", -amount);
        saveAccounts();
        receipt("LOAN PAYMENT SUCCESSFUL", "Amount Repaid", amount, a);
    }
    ui::pause();
}

void printStatement(const Account &a, const string &title) {
    ui::banner(title);

    ui::top();
    ui::kv("Account Holder", a.firstName + " " + a.lastName);
    ui::kv("Account Number", a.phoneNumber);
    ui::kv("Gender", a.gender);
    ui::divider();
    ui::kv("Available Balance", CURRENCY_CODE + " " + money(a.balance), ui::GREEN);
    ui::kv("Outstanding Loan", CURRENCY_CODE + " " + money(a.loanAmount), a.loanAmount > 0 ? ui::YELLOW : ui::WHITE);
    ui::sep();

    ostringstream hdr;
    hdr << left << setw(16) << "DATE" << "  " << setw(12) << "TYPE" << "  "
        << right << setw(13) << "AMOUNT" << "  " << setw(13) << "BALANCE";
    ui::row(hdr.str(), ui::BOLD + ui::CYAN);
    ui::divider();

    if (a.transactions.empty()) {
        ui::row("No transactions yet.", ui::DIM, true);
    } else {
        for (const auto &t : a.transactions) {
            ostringstream r;
            r << left << setw(16) << t.date << "  " << setw(12) << t.type << "  "
              << right << setw(13) << money(t.amount, true) << "  " << setw(13) << money(t.balanceAfter);
            ui::row(r.str(), t.amount >= 0 ? ui::GREEN : ui::RED);
        }
    }
    ui::divider();
    ui::row("Total transactions: " + to_string(a.transactions.size()), ui::DIM);
    ui::bottom();
    ui::pause();
}

void accountStatement() {
    if (loggedInUser.empty()) return;
    printStatement(accounts[loggedInUser], "ACCOUNT STATEMENT");
}

// ==============================================================
//  CUSTOMER DASHBOARD
// ==============================================================
namespace dash {
    using namespace ui;

    // Row whose content already contains color codes / multi-byte symbols.
    // `visible` is the number of characters actually shown on screen.
    void raw(const string &content, int visible) {
        int pad = W - 2 - visible;
        if (pad < 0) pad = 0;
        cout << "  " << FRAME << "║" << RESET << " " << content << RESET
             << string(pad, ' ') << " " << FRAME << "║" << RESET << "\n";
    }

    // ╠══ TITLE ═══════════╣
    void section(const string &title) {
        int fill = W - 4 - (int)title.size();
        cout << "  " << FRAME << "╠══ " << RESET << BOLD << YELLOW << title << RESET
             << FRAME << " " << repeat("═", fill) << "╣" << RESET << "\n";
    }

    string padRight(string s, int n) {
        if ((int)s.size() > n) s = s.substr(0, n);
        return s + string(n - s.size(), ' ');
    }
    string padLeft(string s, int n) {
        if ((int)s.size() > n) s = s.substr(0, n);
        return string(n - s.size(), ' ') + s;
    }

    // Progress bar of `width` visible characters.
    string bar(double frac, int width, const string &color) {
        if (frac < 0) frac = 0;
        if (frac > 1) frac = 1;
        int filled = (int)(frac * width + 0.5);
        return color + repeat("█", filled) + RESET + DIM + repeat("░", width - filled) + RESET;
    }

    // A small card, 18 characters wide and 4 lines tall.
    vector<string> card(const string &label, const string &value, const string &color) {
        const int CARD_INNER = 16;
        return {
            DIM + string("┌") + repeat("─", CARD_INNER) + "┐" + RESET,
            DIM + string("│") + RESET + " " + DIM + padRight(label, CARD_INNER - 1) + RESET + DIM + "│" + RESET,
            DIM + string("│") + RESET + " " + color + BOLD + padRight(value, CARD_INNER - 1) + RESET + DIM + "│" + RESET,
            DIM + string("└") + repeat("─", CARD_INNER) + "┘" + RESET
        };
    }

    void cardRow(const vector<string> &a, const vector<string> &b, const vector<string> &c) {
        for (int i = 0; i < 4; i++)
            raw(a[i] + "   " + b[i] + "   " + c[i], 18 * 3 + 6);
    }

    // Two menu options side by side.
    void option2(int n1, const string &l1, int n2, const string &l2) {
        string left  = "  " + YELLOW + BOLD + "[" + to_string(n1) + "]" + RESET + " " + WHITE + padRight(l1, 24) + RESET;
        string right = YELLOW + BOLD + "[" + to_string(n2) + "]" + RESET + " " + WHITE + padRight(l2, 24) + RESET;
        raw(left + right, 2 + 4 + 24 + 4 + 24);
    }

    string greeting() {
        time_t t = time(nullptr);
        int h = localtime(&t)->tm_hour;
        if (h < 12) return "Good morning";
        if (h < 17) return "Good afternoon";
        return "Good evening";
    }

    string tier(double balance, string &color) {
        if (balance >= 10000000) { color = MAGENTA; return "PLATINUM"; }
        if (balance >= 1000000)  { color = YELLOW;  return "GOLD"; }
        if (balance >= 100000)   { color = WHITE;   return "SILVER"; }
        color = CYAN; return "STANDARD";
    }

    void show(const Account &a) {
        // ---- statistics from the transaction history ----
        double deposits = 0, withdrawn = 0, loansTaken = 0, loansRepaid = 0;
        for (const auto &t : a.transactions) {
            if (t.type == "Deposit")          deposits    += t.amount;
            else if (t.type == "Withdrawal")  withdrawn   += -t.amount;
            else if (t.type == "Loan Credit") loansTaken  += t.amount;
            else if (t.type == "Loan Repaid") loansRepaid += -t.amount;
        }
        double netFlow = deposits - withdrawn;
        string tierColor;
        string tierName = tier(a.balance, tierColor);

        clear();
        cout << "\n";

        // ---- header ----
        top();
        row(BANK_NAME + "  |  CUSTOMER DASHBOARD", BOLD + WHITE, true);
        row(now("%A, %d %B %Y   %H:%M"), DIM, true);
        sep();
        string hello = greeting() + ", " + a.firstName + "!";
        raw(BOLD + CYAN + hello + RESET, (int)hello.size());

        string acct = "Account " + a.phoneNumber;
        string status = "ACTIVE";
        string line = DIM + acct + RESET + "   " + GREEN + "● " + status + RESET
                    + "   " + DIM + "Tier: " + RESET + tierColor + BOLD + tierName + RESET;
        raw(line, (int)acct.size() + 3 + 2 + (int)status.size() + 3 + 6 + (int)tierName.size());

        // ---- balance ----
        section("ACCOUNT OVERVIEW");
        raw(DIM + string("AVAILABLE BALANCE") + RESET, 17);
        string bal = CURRENCY_CODE + " " + money(a.balance);
        raw(GREEN + BOLD + bal + RESET, (int)bal.size());
        raw(DIM + string("All amounts in ") + CURRENCY_CODE + RESET, 15 + (int)CURRENCY_CODE.size());
        blank();
        cardRow(card("TOTAL DEPOSITS", money(deposits), GREEN),
                card("WITHDRAWALS", money(withdrawn), RED),
                card("LOAN DUE", money(a.loanAmount), a.loanAmount > 0 ? YELLOW : WHITE));
        cardRow(card("NET CASH FLOW", money(netFlow, true), netFlow >= 0 ? GREEN : RED),
                card("LOANS REPAID", money(loansRepaid), CYAN),
                card("TRANSACTIONS", to_string(a.transactions.size()), MAGENTA));

        // ---- cash flow chart ----
        section("CASH FLOW");
        double maxV = max({ deposits, withdrawn, loansTaken, 1.0 });
        struct Item { string label; double value; string color; };
        for (const Item &it : { Item{"Deposits", deposits, GREEN},
                                Item{"Withdrawn", withdrawn, RED},
                                Item{"Loans", loansTaken, YELLOW} }) {
            string v = padLeft(money(it.value), 18);
            raw(DIM + padRight(it.label, 11) + RESET + bar(it.value / maxV, 30, it.color)
                + " " + WHITE + v + RESET, 11 + 30 + 1 + 18);
        }

        // ---- loan progress ----
        if (loansTaken > 0) {
            blank();
            double frac = loansRepaid / loansTaken;
            int pct = (int)(frac * 100 + 0.5);
            string p = padLeft(to_string(pct) + "% repaid", 18);
            raw(DIM + padRight("Loan paid", 11) + RESET + bar(frac, 30, CYAN) + " " + WHITE + BOLD + p + RESET,
                11 + 30 + 1 + 18);
        }

        // ---- recent activity ----
        section("RECENT ACTIVITY");
        if (a.transactions.empty()) {
            row("No transactions yet. Make your first deposit below!", DIM, true);
        } else {
            int shown = 0;
            for (int i = (int)a.transactions.size() - 1; i >= 0 && shown < 5; i--, shown++) {
                const Transaction &t = a.transactions[i];
                bool in = t.amount >= 0;
                string c = in ? GREEN : RED;
                string arrow = in ? "▲" : "▼";
                string amt = padLeft(money(t.amount, true), 24);
                raw(c + arrow + RESET + " " + DIM + padRight(t.date, 18) + RESET
                    + WHITE + padRight(t.type, 16) + RESET + c + BOLD + amt + RESET,
                    1 + 1 + 18 + 16 + 24);
            }
        }

        // ---- quick actions ----
        section("QUICK ACTIONS");
        option2(1, "Deposit Money",     2, "Withdraw Money");
        option2(3, "Request a Loan",    4, "Repay Loan");
        option2(5, "Full Statement",    6, "Logout");
        bottom();
        cout << "\n";
    }
}

void mainMenu() {
    while (!loggedInUser.empty()) {
        dash::show(accounts[loggedInUser]);

        switch (readChoice(1, 6)) {
            case 1: deposit(); break;
            case 2: withdraw(); break;
            case 3: requestLoan(); break;
            case 4: payLoan(); break;
            case 5: accountStatement(); break;
            case 6:
                loggedInUser = "";
                ui::success("You have been logged out securely. Goodbye!");
                ui::sleepMs(900);
                return;
        }
    }
}

// ==============================================================
//  QUEUE SIMULATION  (FIFO service using std::queue)
// ==============================================================
void showQueue(queue<string> q) {
    ostringstream os;
    if (q.empty()) os << "(queue is empty)";
    int shown = 0;
    while (!q.empty() && shown < 4) {
        const Account &a = accounts[q.front()];
        os << a.firstName;
        q.pop();
        if (!q.empty()) os << " <- ";
        shown++;
    }
    if (!q.empty()) os << "+" << q.size() << " more";
    string s = os.str();
    if (s.size() > (size_t)ui::W - 12) s = s.substr(0, ui::W - 15) + "...";
    ui::row("Waiting: " + s, ui::DIM);
}

void simulateClientEntryExit() {
    ui::banner("QUEUE SIMULATION  (ENTRY / EXIT)");
    if (accounts.empty()) {
        ui::warn("No clients in the system. Create an account first.");
        ui::pause();
        return;
    }

    // Clients arrive and join the queue
    while (!bankQueue.empty()) bankQueue.pop();
    for (auto &p : accounts) bankQueue.push(p.first);
    int total = (int)bankQueue.size();
    ui::info(to_string(total) + " client(s) have joined the queue. Serving in FIFO order...");
    cout << "\n";

    struct Record { int ticket; string name, in, out; };
    vector<Record> log;
    int ticket = 1;

    while (!bankQueue.empty()) {
        string phone = bankQueue.front();
        bankQueue.pop();
        const Account &a = accounts[phone];
        string name = a.firstName + " " + a.lastName;
        ostringstream tk;
        tk << "#" << setw(3) << setfill('0') << ticket;

        ui::top();
        ui::row("NOW SERVING  " + tk.str() + "   " + name, ui::BOLD + ui::YELLOW);
        ui::divider();
        string in = ui::now("%H:%M:%S");
        ui::kv("Entry time", in, ui::GREEN);
        showQueue(bankQueue);
        ui::bottom();

        ui::progress("Serving", 2500);

        string out = ui::now("%H:%M:%S");
        cout << "  " << ui::RED << "  Exit time: " << ui::BOLD << out << ui::RESET << "\n\n";
        log.push_back({ ticket, name, in, out });
        ticket++;
    }

    // Summary table
    ui::top();
    ui::row("SERVICE SUMMARY", ui::BOLD + ui::WHITE, true);
    ui::sep();
    ostringstream hdr;
    hdr << left << setw(8) << "TICKET" << setw(28) << "CLIENT" << setw(12) << "ENTRY" << setw(12) << "EXIT";
    ui::row(hdr.str(), ui::BOLD + ui::CYAN);
    ui::divider();
    for (const auto &r : log) {
        ostringstream tk, line;
        tk << "#" << setw(3) << setfill('0') << r.ticket;
        string nm = r.name.size() > 26 ? r.name.substr(0, 23) + "..." : r.name;
        line << left << setw(8) << tk.str() << setw(28) << nm << setw(12) << r.in << setw(12) << r.out;
        ui::row(line.str());
    }
    ui::divider();
    ui::row("All " + to_string(total) + " client(s) served successfully.", ui::GREEN);
    ui::bottom();
    ui::pause();
}

// ==============================================================
//  ADMIN DASHBOARD
// ==============================================================
namespace admin {
    using namespace ui;
    using dash::raw; using dash::section; using dash::padLeft; using dash::padRight;
    using dash::bar; using dash::card; using dash::cardRow; using dash::option2;

    // Change these before using the system for real.
    const string ADMIN_USER = "admin";
    const string ADMIN_PASS = "admin123";

    // One transaction together with the client it belongs to.
    struct Activity { string date, client, phone, type; double amount; };

    vector<Activity> allActivity() {
        vector<Activity> v;
        for (const auto &p : accounts)
            for (const auto &t : p.second.transactions)
                v.push_back({ t.date, p.second.firstName + " " + p.second.lastName,
                              p.first, t.type, t.amount });
        // Newest first ("YYYY-MM-DD HH:MM" sorts correctly as text)
        stable_sort(v.begin(), v.end(),
                    [](const Activity &a, const Activity &b) { return a.date > b.date; });
        return v;
    }

    string fullName(const Account &a) { return a.firstName + " " + a.lastName; }

    bool login() {
        banner("ADMINISTRATOR LOGIN");
        for (int attempt = 1; attempt <= 3; attempt++) {
            string user = readLine("Admin Username");
            string pass = getPassword("Admin Password");
            if (user == ADMIN_USER && pass == ADMIN_PASS) {
                success("Administrator access granted.");
                sleepMs(800);
                return true;
            }
            error("Access denied. (" + to_string(3 - attempt) + " attempt(s) left)");
            cout << "\n";
        }
        warn("Too many failed attempts. Returning to the main menu.");
        pause();
        return false;
    }

    // ---------------- Home screen ----------------
    void home() {
        double deposits = 0, loans = 0;
        int borrowers = 0, txCount = 0, today = 0;
        string todayStr = now("%Y-%m-%d");
        for (const auto &p : accounts) {
            const Account &a = p.second;
            deposits += a.balance;
            loans += a.loanAmount;
            if (a.loanAmount > 0) borrowers++;
            txCount += (int)a.transactions.size();
            for (const auto &t : a.transactions)
                if (t.date.compare(0, 10, todayStr) == 0) today++;
        }

        clear();
        cout << "\n";
        top();
        row(BANK_NAME + "  |  ADMINISTRATOR CONSOLE", BOLD + WHITE, true);
        row(now("%A, %d %B %Y   %H:%M"), DIM, true);
        sep();
        string who = "Signed in as: Administrator";
        raw(BOLD + MAGENTA + who + RESET + "   " + GREEN + "● SYSTEM ONLINE" + RESET,
            (int)who.size() + 3 + 15);

        // Bank-wide statistics
        section("BANK OVERVIEW");
        cardRow(card("TOTAL CLIENTS", to_string(accounts.size()), CYAN),
                card("FUNDS HELD", money(deposits), GREEN),
                card("LOANS OUT", money(loans), loans > 0 ? YELLOW : WHITE));
        cardRow(card("TRANSACTIONS", to_string(txCount), MAGENTA),
                card("BORROWERS", to_string(borrowers), YELLOW),
                card("TODAY'S TXNS", to_string(today), BLUE));

        // Top clients chart
        section("TOP CLIENTS BY BALANCE");
        vector<const Account *> list;
        for (const auto &p : accounts) list.push_back(&p.second);
        sort(list.begin(), list.end(),
             [](const Account *a, const Account *b) { return a->balance > b->balance; });
        if (list.empty()) {
            row("No clients registered yet.", DIM, true);
        } else {
            double maxB = max(list[0]->balance, 1.0);
            for (size_t i = 0; i < list.size() && i < 5; i++) {
                raw(DIM + padRight(fullName(*list[i]), 16) + RESET + " "
                    + bar(list[i]->balance / maxB, 26, GREEN) + " "
                    + WHITE + padLeft(money(list[i]->balance), 16) + RESET,
                    16 + 1 + 26 + 1 + 16);
            }
        }

        // Live activity feed
        section("LATEST CLIENT ACTIVITY");
        vector<Activity> acts = allActivity();
        if (acts.empty()) {
            row("No activity recorded yet.", DIM, true);
        } else {
            for (size_t i = 0; i < acts.size() && i < 6; i++) {
                const Activity &x = acts[i];
                bool in = x.amount >= 0;
                string c = in ? GREEN : RED;
                raw(c + (in ? "▲" : "▼") + RESET + " " + DIM + padRight(x.date.substr(5), 12) + RESET
                    + WHITE + padRight(x.client, 16) + RESET + DIM + padRight(x.type, 12) + RESET
                    + c + BOLD + padLeft(money(x.amount, true), 18) + RESET,
                    1 + 1 + 12 + 16 + 12 + 18);
            }
        }

        section("CLIENT MANAGEMENT  (CRUD)");
        option2(1, "Add New Client",     2, "View All Clients");
        option2(3, "View Client Details",4, "Edit Client");
        raw("  " + RED + BOLD + "[5]" + RESET + " " + WHITE + "Delete Client" + RESET, 2 + 3 + 1 + 13);
        section("REPORTS & TOOLS");
        option2(6, "Full Activity Log",  7, "Loan Report");
        option2(8, "Queue Simulation",   9, "Logout");
        bottom();
        cout << "\n";
    }

    // ---------------- 1. All clients ----------------
    void allClients() {
        banner("CLIENT DIRECTORY");
        vector<const Account *> list;
        for (const auto &p : accounts) list.push_back(&p.second);
        sort(list.begin(), list.end(),
             [](const Account *a, const Account *b) { return fullName(*a) < fullName(*b); });

        top();
        ostringstream hdr;
        hdr << left << setw(4) << "#" << setw(16) << "CLIENT" << setw(11) << "PHONE"
            << right << setw(13) << "BALANCE" << setw(12) << "LOAN" << setw(4) << "TX";
        row(hdr.str(), BOLD + CYAN);
        divider();

        double totB = 0, totL = 0;
        int n = 1;
        for (const Account *a : list) {
            ostringstream r;
            r << left << setw(4) << n++ << setw(16) << padRight(fullName(*a), 15)
              << setw(11) << padRight(a->phoneNumber, 10)
              << right << setw(13) << money(a->balance) << setw(12) << money(a->loanAmount)
              << setw(4) << a->transactions.size();
            row(r.str(), a->loanAmount > 0 ? YELLOW : WHITE);
            totB += a->balance;
            totL += a->loanAmount;
        }
        if (list.empty()) row("No clients registered yet.", DIM, true);

        divider();
        ostringstream tot;
        tot << left << setw(31) << "TOTAL" << right << setw(13) << money(totB) << setw(12) << money(totL);
        row(tot.str(), BOLD + GREEN);
        bottom();
        cout << "  " << DIM << "Clients shown in yellow have an outstanding loan." << RESET << "\n";
        pause();
    }

    // ---------------- Client picker (shared by Read / Update / Delete) ----------------
    // Shows a compact list and lets the admin pick by list number or phone number.
    // Returns the client's phone number, or "" if cancelled / not found.
    string selectClient(const string &title) {
        banner(title);
        if (accounts.empty()) { warn("No clients registered yet."); pause(); return ""; }

        vector<const Account *> list;
        for (const auto &p : accounts) list.push_back(&p.second);
        sort(list.begin(), list.end(),
             [](const Account *a, const Account *b) { return fullName(*a) < fullName(*b); });

        top();
        ostringstream hdr;
        hdr << left << setw(5) << "#" << setw(24) << "CLIENT" << setw(14) << "PHONE"
            << right << setw(17) << "BALANCE";
        row(hdr.str(), BOLD + CYAN);
        divider();
        for (size_t i = 0; i < list.size(); i++) {
            ostringstream r;
            r << left << setw(5) << (i + 1) << setw(24) << padRight(fullName(*list[i]), 23)
              << setw(14) << list[i]->phoneNumber << right << setw(17) << money(list[i]->balance);
            row(r.str());
        }
        bottom();
        cout << "\n";

        string s = readLine("Client # or phone number (0 = cancel)");
        if (s == "0") return "";
        if (accounts.count(s)) return s;
        bool digits = s.find_first_not_of("0123456789") == string::npos;
        if (digits && s.size() <= 4) {
            int idx = stoi(s);
            if (idx >= 1 && idx <= (int)list.size()) return list[idx - 1]->phoneNumber;
        }
        error("No client matches '" + s + "'.");
        pause();
        return "";
    }

    void clientCard(const Account &a) {
        top();
        row("CLIENT PROFILE", BOLD + WHITE, true);
        divider();
        kv("Full Name", fullName(a), CYAN);
        kv("Phone / Account No.", a.phoneNumber);
        kv("Gender", a.gender);
        kv("Password", string(a.password.size(), '*'));
        divider();
        kv("Balance", CURRENCY_CODE + " " + money(a.balance), GREEN);
        kv("Outstanding Loan", CURRENCY_CODE + " " + money(a.loanAmount), a.loanAmount > 0 ? YELLOW : WHITE);
        kv("Transactions", to_string(a.transactions.size()));
        bottom();
    }

    // ---------------- CREATE ----------------
    void addClient() { createAccount(true); }

    // ---------------- READ ----------------
    void clientDetails() {
        string phone = selectClient("VIEW CLIENT DETAILS");
        if (phone.empty()) return;
        printStatement(accounts[phone], "CLIENT DETAILS  -  " + fullName(accounts[phone]));
    }

    // ---------------- UPDATE ----------------
    void editClient() {
        string phone = selectClient("EDIT CLIENT  -  SELECT CLIENT");
        if (phone.empty()) return;

        while (true) {
            Account &a = accounts[phone];
            banner("EDIT CLIENT  -  " + fullName(a));
            clientCard(a);
            cout << "\n";
            top();
            row("WHAT WOULD YOU LIKE TO UPDATE?", BOLD + YELLOW, true);
            divider();
            option2(1, "First Name",       2, "Last Name");
            option2(3, "Gender",           4, "Phone Number");
            option2(5, "Reset Password",   6, "Adjust Balance");
            option2(7, "Clear Loan",       8, "Done");
            bottom();
            cout << "\n";

            int c = readChoice(1, 8);
            if (c == 8) return;
            cout << "\n";

            switch (c) {
                case 1: a.firstName = readLine("New first name"); success("First name updated."); break;
                case 2: a.lastName  = readLine("New last name");  success("Last name updated.");  break;
                case 3: a.gender    = readGender("New gender (M/F)"); success("Gender updated."); break;
                case 4: {
                    string np = readNewPhone("New phone number");
                    if (np.empty()) break;
                    Account moved = a;               // re-key the hash map entry
                    moved.phoneNumber = np;
                    accounts.erase(phone);
                    accounts[np] = moved;
                    phone = np;
                    success("Phone number changed to " + np + ".");
                    break;
                }
                case 5:
                    a.password = readNewPassword("New password");
                    success("Password has been reset.");
                    break;
                case 6: {
                    info("Current balance: " + CURRENCY_CODE + " " + money(a.balance));
                    cout << "\n";
                    bool credit = readYesNo("Add money? Y = credit, N = debit");
                    double amt = readAmount(credit ? "Credit amount" : "Debit amount");
                    if (!credit && amt > a.balance) { error("Debit exceeds the client's balance."); break; }
                    a.balance += credit ? amt : -amt;
                    addTransaction(a, credit ? "Admin Credit" : "Admin Debit", credit ? amt : -amt);
                    success("Balance adjusted. New balance: " + CURRENCY_CODE + " " + money(a.balance));
                    break;
                }
                case 7:
                    if (a.loanAmount <= 0) { info("This client has no outstanding loan."); break; }
                    if (readYesNo("Write off loan of " + CURRENCY_CODE + " " + money(a.loanAmount) + "?")) {
                        addTransaction(a, "Loan Waived", 0);
                        a.loanAmount = 0;
                        success("Loan cleared.");
                    }
                    break;
            }
            saveAccounts();
            sleepMs(1000);
        }
    }

    // ---------------- DELETE ----------------
    void deleteClient() {
        string phone = selectClient("DELETE CLIENT  -  SELECT CLIENT");
        if (phone.empty()) return;
        const Account &a = accounts[phone];
        string name = fullName(a);

        banner("DELETE CLIENT");
        clientCard(a);
        if (a.balance > 0)
            warn("This client still holds " + CURRENCY_CODE + " " + money(a.balance) + ". Pay it out before closing.");
        if (a.loanAmount > 0)
            warn("This client has an outstanding loan of " + CURRENCY_CODE + " " + money(a.loanAmount) + ".");
        cout << "\n  " << RED << BOLD << "This action is permanent and cannot be undone." << RESET << "\n\n";

        string confirm = readLine("Type DELETE to confirm");
        if (confirm != "DELETE") {
            info("Deletion cancelled. No changes were made.");
            pause();
            return;
        }
        accounts.erase(phone);
        saveAccounts();
        success("Client " + name + " (" + phone + ") has been deleted.");
        pause();
    }

    // ---------------- 3. Activity log ----------------
    void activityLog() {
        banner("ACTIVITY LOG");
        top();
        row("Filter:  [1] All  [2] Deposits  [3] Withdrawals  [4] Loans", WHITE, true);
        bottom();
        cout << "\n";
        int f = readChoice(1, 4);

        vector<Activity> acts = allActivity();
        banner("ACTIVITY LOG");
        top();
        ostringstream hdr;
        hdr << left << setw(18) << "DATE" << setw(17) << "CLIENT" << setw(12) << "TYPE"
            << right << setw(13) << "AMOUNT";
        row(hdr.str(), BOLD + CYAN);
        divider();

        double in = 0, out = 0;
        int shown = 0;
        const int LIMIT = 40;
        for (const Activity &x : acts) {
            bool keep = f == 1
                     || (f == 2 && x.type == "Deposit")
                     || (f == 3 && x.type == "Withdrawal")
                     || (f == 4 && x.type.rfind("Loan", 0) == 0);
            if (!keep) continue;
            if (x.amount >= 0) in += x.amount; else out += -x.amount;
            if (shown++ >= LIMIT) continue;   // keep totals, limit rows on screen
            ostringstream r;
            r << left << setw(18) << x.date << setw(17) << padRight(x.client, 16)
              << setw(12) << x.type << right << setw(13) << money(x.amount, true);
            row(r.str(), x.amount >= 0 ? GREEN : RED);
        }
        if (shown == 0) row("No matching activity.", DIM, true);
        if (shown > LIMIT) row("... " + to_string(shown - LIMIT) + " older record(s) not shown", DIM, true);
        divider();
        kv("Records", to_string(shown));
        kv("Total money in",  CURRENCY_CODE + " " + money(in),  GREEN);
        kv("Total money out", CURRENCY_CODE + " " + money(out), RED);
        bottom();
        pause();
    }

    // ---------------- 4. Loan report ----------------
    void loanReport() {
        banner("LOAN PORTFOLIO REPORT");
        vector<const Account *> list;
        double total = 0;
        for (const auto &p : accounts)
            if (p.second.loanAmount > 0) { list.push_back(&p.second); total += p.second.loanAmount; }
        sort(list.begin(), list.end(),
             [](const Account *a, const Account *b) { return a->loanAmount > b->loanAmount; });

        top();
        kv("Active borrowers", to_string(list.size()));
        kv("Total outstanding", CURRENCY_CODE + " " + money(total), YELLOW);
        section("BORROWERS  (share of total outstanding)");
        if (list.empty()) {
            row("No outstanding loans. The portfolio is clear!", GREEN, true);
        } else {
            for (const Account *a : list) {
                double share = a->loanAmount / total;
                string pct = padLeft(to_string((int)(share * 100 + 0.5)) + "%", 7);
                raw(WHITE + padRight(fullName(*a), 16) + RESET + YELLOW + BOLD
                    + padLeft(money(a->loanAmount), 14) + RESET + "  "
                    + bar(share, 20, YELLOW) + " " + DIM + pct + RESET,
                    16 + 14 + 2 + 20 + 1 + 7);
            }
        }
        bottom();
        pause();
    }

    void menu() {
        while (true) {
            home();
            switch (readChoice(1, 9)) {
                case 1: addClient(); break;
                case 2: allClients(); break;
                case 3: clientDetails(); break;
                case 4: editClient(); break;
                case 5: deleteClient(); break;
                case 6: activityLog(); break;
                case 7: loanReport(); break;
                case 8: simulateClientEntryExit(); break;
                case 9:
                    success("Administrator logged out.");
                    sleepMs(800);
                    return;
            }
        }
    }
}

// ==============================================================
//  MAIN
// ==============================================================
int main() {
    ui::init();
    loadAccounts();

    while (true) {
        ui::banner("MAIN MENU");
        ui::top();
        ui::row("Registered clients: " + to_string(accounts.size()), ui::DIM, true);
        ui::sep();
        ui::blank();
        ui::option(1, "Create New Account");
        ui::option(2, "Login to Your Account");
        ui::option(3, "Administrator Login");
        ui::option(4, "Queue Simulation (Entry / Exit Time)");
        ui::option(5, "Exit");
        ui::blank();
        ui::bottom();
        cout << "\n";

        int choice = readChoice(1, 5);
        if (choice == 1)      createAccount();
        else if (choice == 2) { if (login()) mainMenu(); }
        else if (choice == 3) { if (admin::login()) admin::menu(); }
        else if (choice == 4) simulateClientEntryExit();
        else {
            ui::clear();
            cout << "\n";
            ui::top();
            ui::row("Thank you for banking with " + BANK_NAME + "!", ui::BOLD + ui::GREEN, true);
            ui::row("Have a wonderful day.", ui::DIM, true);
            ui::bottom();
            cout << "\n";
            break;
        }
    }
    return 0;
}
