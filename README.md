# 🏦 Multithreaded Bank Teller System

A concurrent **bank management server** implemented in **C**, supporting multiple clients at the same time using TCP sockets, pthreads, and semaphores.  
The system simulates real bank teller operations such as deposits, withdrawals, transfers, bill payments, and mini-statements.

---

## 🧾 Table of Contents
- [Overview](#-overview)
- [Features](#-features)
- [Tech-Stack](#-tech-stack)
- [Project-Structure](#-project-structure)
- [Installation](#-installation)
- [How-to-Run](#-how-to-run)
- [Usage](#-usage)
- [Example-Session](#-example-session)
- [Concurrency-Design](#-concurrency-design)
- [Future-Enhancements](#-future-enhancements)
- [License](#-license)
- [Authors](#-authors)

---

## 📝 Overview

This project implements a **bank teller server** program that:
- accepts **multiple simultaneous clients**
- authenticates users using **username and PIN**
- performs **bank transactions safely** using synchronization
- stores account and transaction data persistently in files

It is designed as an academic project for learning:
- socket programming
- operating systems concepts
- multithreading
- synchronization

---

## 🚀 Features

- ✔ Multi-client handling (multiple users at once)
- ✔ Login authentication (username + PIN)
- ✔ Check account balance
- ✔ Cash deposit
- ✔ Cash withdrawal
- ✔ Fund transfer
- ✔ Utility bill payment
- ✔ Mini-statement / transaction history
- ✔ Logout and session handling

---

## 🛠 Tech Stack

- **Language:** C  
- **Networking:** TCP Sockets  
- **Concurrency:** pthreads  (POSIX)
- **Synchronization:** semaphores / mutex  
- **Storage:** text file logs or simple database  
- **OS:** Linux / Ubuntu recommended  
  - (Windows supported via WSL or MinGW)

---

## 📂 Project Structure
```
bank-teller-system/
├── server.c              # Main server program
├── accounts.txt          # User account records
├── transactions.txt      # Transaction log / mini statement
├── Makefile              # Build automation (optional)
└── README.md             # Project documentation
```



---

## 🔧 Installation

### Install build tools (Ubuntu / Debian)
sudo apt update
sudo apt install build-essential



---

## ▶️ How to Run

### 1. Compile the server
gcc server.c -o server -lpthread

shell


### 2. Start the server
./server

pgsql


### 3. Connect clients (any of the following)
nc localhost 8080


or another C/Python socket client

---

## 📌 Usage

After connecting, the client will see a menu like:

- login with username and PIN  
- select operation:
  - check balance  
  - deposit  
  - withdraw  
  - transfer funds  
  - pay bills  
  - view mini statement  
  - logout  

---

## 🧪 Example Session

Welcome to Bank Server
Enter Username:
Enter PIN:

Check Balance

Deposit

Withdraw

Transfer

Pay Bills

Mini Statement

Logout



---

## 🔒 Concurrency Design

This system demonstrates:

- multithreading using pthreads  
- one thread per client connection  
- synchronization for shared account records  
- prevention of:
  - race conditions  
  - inconsistent balances  
  - lost updates  

---

## 🌱 Future Enhancements

Possible extensions:

- GUI client application
- Encrypted communication (TLS)
- Admin dashboard
- MySQL / SQLite database backend
- Account creation & deletion
- Interest calculations

---

## 📄 License

This project is for **educational and academic use only**.  
You may study, modify, and extend it for learning purposes.

---

## 👨‍💻 Authors

- Ahsan Faizan  
- Ahzam Hassan
- Ali samad
- Ahmed Mirza 
