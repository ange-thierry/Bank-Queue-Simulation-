# 🏦 Secure Trust Bank: Bank Queue Simulation System

A console banking application written in **C++17**. Customers can open accounts, deposit, withdraw, take and repay loans, and view statements. Administrators can manage clients, read reports and run a **FIFO queue simulation** of clients entering and leaving the bank.

The interface runs entirely in the terminal and uses ANSI colors, box-drawing characters, live progress bars, charts and dashboards.

<p align="center">
  <img src="docs/screenshots/customer-dashboard.svg" alt="Customer dashboard" width="560">
</p>

---

## 📑 Table of Contents

- [Features](#-features)
- [Screenshots](#-screenshots)
- [Data Structures Used](#-data-structures-used)
- [Getting Started](#-getting-started)
- [How to Use](#-how-to-use)
- [Data Storage](#-data-storage)
- [Project Structure](#-project-structure)
- [Code Overview](#-code-overview)
- [Limitations & Future Improvements](#-limitations--future-improvements)

---

## ✨ Features

### 👤 Customer
| Feature | Description |
|---|---|
| **Open an account** | Register with first name, last name, gender, phone number and a password. The phone number becomes the account number. |
| **Secure login** | Password input is masked with `*`. After 3 failed attempts you are returned to the main menu. |
| **Deposit** | Add money to the account. |
| **Withdraw** | Withdrawals larger than the available balance are refused. |
| **Request a loan** | The loan is credited to the balance straight away and tracked as outstanding debt. |
| **Repay a loan** | Pay part or all of the loan, as long as the balance covers it. |
| **Dashboard** | Greeting, account tier (Standard / Silver / Gold / Platinum), summary cards, cash-flow bar chart, loan repayment progress and the 5 most recent transactions. |
| **Account statement** | Full transaction history with the running balance. |

### 🛡️ Administrator
| Feature | Description |
|---|---|
| **Admin console** | Bank-wide totals (clients, funds held, loans out, transactions, borrowers, today's transactions), a chart of the top clients by balance and a live activity feed. |
| **Client CRUD** | **C**reate clients (with an optional opening deposit), **R**ead the client list or one client's details, **U**pdate name, gender, phone number or password, adjust the balance or write off a loan, and **D**elete a client (you must type `DELETE` to confirm). |
| **Activity log** | Every transaction across all clients, newest first, filterable by deposits, withdrawals or loans, with totals for money in and money out. |
| **Loan report** | All borrowers ranked by amount owed, with each one's share of the total shown as a bar. |
| **Queue simulation** | Runs the queue simulation described below. |

### 🚶 Queue Simulation (Entry / Exit)
Every registered client joins a `std::queue` and is served in **First-In, First-Out** order. Each client gets a ticket number, an **entry time**, an animated service progress bar and an **exit time**. When the queue is empty, a service summary table is printed.

---

## 📸 Screenshots

> These screenshots come from a real run of the program with fictional demo clients.

### Main menu
<img src="docs/screenshots/main-menu.svg" alt="Main menu" width="560">

### Customer dashboard
<img src="docs/screenshots/customer-dashboard.svg" alt="Customer dashboard" width="560">

### Account statement
<img src="docs/screenshots/account-statement.svg" alt="Account statement" width="560">

### Administrator console
<img src="docs/screenshots/admin-console.svg" alt="Administrator console" width="560">

### Client directory
<img src="docs/screenshots/client-directory.svg" alt="Client directory" width="560">

### Loan portfolio report
<img src="docs/screenshots/loan-report.svg" alt="Loan report" width="560">

### Queue simulation (FIFO)
<img src="docs/screenshots/queue-simulation.svg" alt="Queue simulation" width="560">

---

## 🧱 Data Structures Used

| Structure | Where | Why |
|---|---|---|
| `std::queue<string>` | `bankQueue` | Models the waiting line. Clients are served strictly in arrival order (FIFO): `push()` when they arrive, `front()` + `pop()` when they are served. |
| `std::unordered_map<string, Account>` | `accounts` | Looks up an account by phone number in **O(1)** average time, which is used for login, transactions and admin edits. |
| `std::vector<Transaction>` | `Account::transactions` | Stores each account's history in order. It is used for statements, dashboard statistics and the activity log. |
| `struct Account` / `struct Transaction` | Data model | Groups each customer's fields and each transaction's date, type, amount and resulting balance. |

---

## 🚀 Getting Started

### Requirements
- A C++17 compiler: **g++** (MinGW-w64 / MSYS2 on Windows, GCC on Linux), **clang++** or **MSVC**
- A terminal that supports ANSI colors and UTF-8, such as Windows Terminal, the Windows 10/11 console, or any Linux/macOS terminal

### Build

**Windows (MinGW / MSYS2):**
```bash
g++ -std=c++17 -O2 -static -o main.exe main.cpp
```
> 💡 `-static` puts the C++ runtime inside the `.exe`, so it runs on any Windows PC. Without it, the program will only start where the MinGW DLLs (such as `libstdc++-6.dll`) are on the `PATH`.

**Linux / macOS:**
```bash
g++ -std=c++17 -O2 -o main main.cpp
```

**MSVC (Developer Command Prompt):**
```bat
cl /std:c++17 /EHsc /utf-8 main.cpp
```

### Run
```bash
./main.exe      # Windows
./main          # Linux / macOS
```

The program creates `accounts.txt` in the current folder the first time an account is saved.

---

## 🕹️ How to Use

### Main menu
| Key | Action |
|---|---|
| `1` | Create a new account |
| `2` | Log in to your account (phone number + password) |
| `3` | Administrator login |
| `4` | Run the queue simulation |
| `5` | Exit |

### Customer dashboard
| Key | Action | Key | Action |
|---|---|---|---|
| `1` | Deposit money | `2` | Withdraw money |
| `3` | Request a loan | `4` | Repay loan |
| `5` | Full statement | `6` | Logout |

### Administrator login

| Username | Password |
|---|---|
| `admin` | `admin123` |

> ⚠️ These credentials are hard-coded in `main.cpp` (`admin::ADMIN_USER` / `admin::ADMIN_PASS`). Change them before using the program for anything beyond a demo.

### Administrator console
| Key | Action | Key | Action |
|---|---|---|---|
| `1` | Add new client | `2` | View all clients |
| `3` | View client details | `4` | Edit client |
| `5` | Delete client | `6` | Full activity log |
| `7` | Loan report | `8` | Queue simulation |
| `9` | Logout | | |

### Input rules
- Phone numbers: **7–15 digits** and unique per account
- Passwords: at least **4 characters**, entered twice to confirm
- Amounts: positive numbers in **RWF** (Rwandan Franc)
- The `|` character is not allowed in any field because it is the separator in the data file

---

## 💾 Data Storage

All data is saved to **`accounts.txt`** after every change and loaded again when the program starts. The file uses plain text with `|` as the field separator:

```text
<phone>|<first name>|<last name>|<gender>|<password>|<balance>|<loan>|<transaction count>
<date>|<type>|<amount>|<balance after>          ← one line per transaction
```

Example:
```text
0788123456|Aline|Mukamana|Female|pw1234|205000.00|0.00|2
2026-12-12 23:25|Deposit|250000.00|250000.00
2026-12-12 23:25|Withdrawal|-45000.00|205000.00
```

Transaction types: `Deposit`, `Withdrawal`, `Loan Credit`, `Loan Repaid`, `Admin Credit`, `Admin Debit`, `Loan Waived`.

> ⚠️ Passwords are stored **in plain text**. `accounts.txt` is listed in `.gitignore` so real account data is never committed.

---

## 📁 Project Structure

```text
BankSimulate/
├── main.cpp                 # Complete application source
├── README.md                # This file
├── .gitignore               # Excludes the build output and accounts.txt
└── docs/
    └── screenshots/         # Images used in this README
```

---

## 🔍 Code Overview

`main.cpp` is split into clearly marked sections:

| Section | Contents |
|---|---|
| **Data model** | `Transaction`, `Account`, global `accounts` map and `bankQueue` |
| **UI toolkit** (`namespace ui`) | ANSI colors, box drawing (`top`, `row`, `kv`, `bottom` …), banners, status messages, progress bar |
| **Helpers** | Money formatting with thousands separators (`money`), validated input (`readLine`, `readAmount`, `readChoice`), masked password input (`getPassword`, which works on both Windows and POSIX) |
| **Persistence** | `saveAccounts()` / `loadAccounts()` |
| **Account management** | `createAccount()` and `login()` |
| **Banking operations** | `deposit()`, `withdraw()`, `requestLoan()`, `payLoan()`, `printStatement()` |
| **Customer dashboard** (`namespace dash`) | Cards, bar charts, recent activity, quick actions |
| **Queue simulation** | `simulateClientEntryExit()` and `showQueue()` |
| **Admin dashboard** (`namespace admin`) | Console home, CRUD screens, activity log, loan report |
| **`main()`** | Main menu loop |

---

## 🧭 Limitations & Future Improvements

- 🔐 Hash passwords (e.g. SHA-256 with a salt) instead of storing them in plain text
- 🔑 Move the admin credentials out of the source code
- 💸 Add loan approval rules, interest and a credit limit (loans are currently approved automatically)
- 🔁 Add transfers between accounts
- ⏱️ Use random arrival and service times in the queue simulation to make it more realistic
- 🗄️ Replace the text file with a database such as SQLite
#   B a n k - Q u e u e - S i m u l a t i o n -  
 