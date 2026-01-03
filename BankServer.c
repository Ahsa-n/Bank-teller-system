//CODE OF SERVER 

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <time.h> 
#include <semaphore.h>

#define MaxInputSize 1024
#define MaxAccounts 20
#define PORT 12345

double bankBalance = 1000000;
sem_t rw_mutex;    // For read/write lock
sem_t reader_mutex; // Protect reader_count
int reader_count = 0;

sem_t feeSem;
float fees = 10.0; // initially Rs10 fee
int serverSocket;  // TCP server socket


typedef struct {
    char name[100];
    double balance;
    int inSession;
    int pin;
    int pinAttempts;
    int locked;
    pthread_mutex_t accountLock;
    int firstSessionDone;
    int vip; 
} Account;

typedef struct {
    char billName[100];
    char billNumber[100];
    double amount;
    char dueDate[20];
    char consumerNumber[100];
    int isPaid;  // 0 = unpaid, 1 = paid
} Bill;

typedef struct {
    char categoryName[50];
    Bill bills[MaxAccounts]; // max bills per category
    int numBills;
} BillCategory;

typedef struct {
    Account accounts[MaxAccounts];
    BillCategory billCategories[3]; // 3 bill categories (Utility, Entertainment, Custom)
    int numAccounts;
    pthread_mutex_t mutex;
} Bank;

Bank bank;

void startRead() {
    sem_wait(&reader_mutex);
    reader_count++;
    if (reader_count == 1) {
        sem_wait(&rw_mutex); // first reader locks writers
    }
    sem_post(&reader_mutex);
}

void endRead() {
    sem_wait(&reader_mutex);
    reader_count--;
    if (reader_count == 0) {
        sem_post(&rw_mutex); // last reader unlocks writers
    }
    sem_post(&reader_mutex);
}

void startWrite() {
    sem_wait(&rw_mutex); // writer needs exclusive access
}

void endWrite() {
    sem_post(&rw_mutex);
}

static void LOCK(pthread_mutex_t *mutex) {
    if (pthread_mutex_lock(mutex) != 0) {
        perror("Mutex lock error");
        exit(1);
    }
}

static void UNLOCK(pthread_mutex_t *mutex) {
    if (pthread_mutex_unlock(mutex) != 0) {
        perror("Mutex unlock error");
        exit(1);
    }
}

ssize_t socketRead(int clientID, char *buffer, size_t bufferSize) {
    ssize_t bytesRead = read(clientID, buffer, bufferSize - 1);
    if (bytesRead < 0) {
        perror("Socket read error");
        return -1;
    }
    buffer[bytesRead] = '\0';
    return bytesRead;
}

Account* findAccount(char *name) {
    for (int i = 0; i < bank.numAccounts; i++) {
        if (strcmp(bank.accounts[i].name, name) == 0) {
            return &bank.accounts[i];
        }
    }
    return NULL;
}

void *unlockAccountAfterTimeout(void *arg) {
    Account *acc = (Account *)arg;
    sleep(20);  
    LOCK(&acc->accountLock);
    acc->locked = 0;
    acc->pinAttempts = 0;
    printf("Account %s unlocked after timeout.\n", acc->name);
    UNLOCK(&acc->accountLock);
    return NULL;
}

void *socketService(void *clientSocket) {
    int clientID = *(int *)clientSocket;
    free(clientSocket);

    char input[MaxInputSize];
    char response[MaxInputSize];
    ssize_t inputSize;
    Account *currentAccount = NULL;

    while (1) {
        inputSize = socketRead(clientID, input, sizeof(input));
        if (inputSize <= 0) {
            printf("Client disconnected.\n");
            break;
        }

        input[strcspn(input, "\n")] = 0;
        char *command = strtok(input, " ");
        if (command == NULL) {
            snprintf(response, sizeof(response), "Invalid Command\n");
            write(clientID, response, strlen(response));
            continue;
        }

        if (strcmp(command, "open") == 0) {
            //LOCK(&bank.mutex);
            if (bank.numAccounts < MaxAccounts) {
                char *accountName = strtok(NULL, " ");
                if (accountName && findAccount(accountName) == NULL) {
                    sleep(1);
                    write(clientID, "Enter a 4-digit PIN:\n", 22);
                    inputSize = socketRead(clientID, input, sizeof(input));
                  //  if (inputSize <= 0) {
                    //    UNLOCK(&bank.mutex);
                      //  break;
                    //}
                    int pin = atoi(input);
                    if (pin < 1000 || pin > 9999) {
                        sleep(1);
                        snprintf(response, sizeof(response), "PIN must be a 4-digit number.\n");
                    } else {
                     LOCK(&bank.mutex);
                        Account *newAcc = &bank.accounts[bank.numAccounts];
                        strcpy(newAcc->name, accountName);
                        newAcc->vip = 0;
                        newAcc->balance = 0;
                        newAcc->inSession = 0;
                        newAcc->pin = pin;
                        newAcc->pinAttempts = 0;
                        newAcc->firstSessionDone = 0;
                        newAcc->locked = 0;
                        pthread_mutex_init(&newAcc->accountLock, NULL);
                       
                        bank.numAccounts++;
                        UNLOCK(&bank.mutex);
                char filename[100];
                snprintf(filename, sizeof(filename), "%s.txt", accountName);

                FILE *fp = fopen(filename, "w");
                if (fp != NULL) {
                    time_t now = time(NULL);
                    struct tm *t = localtime(&now);

                    fprintf(fp, "Account Name: %s\n", accountName);
                    fprintf(fp, "Created On : %02d-%02d-%04d %02d:%02d:%02d\n",
                        t->tm_mday, t->tm_mon + 1, t->tm_year + 1900,
                        t->tm_hour, t->tm_min, t->tm_sec);

                    fclose(fp);
                } else {
                    printf("Error: Could not create account file for %s\n", accountName);
                }
                // --- End file creation ---
                        sleep(1);
                        snprintf(response, sizeof(response), 
                                 "Account created. Session opened for %s\n", accountName);
                    }
                } else {
                    sleep(1);
                    snprintf(response, sizeof(response), "Invalid or existing account name.\n");
                }
            } else {
                sleep(1);
                snprintf(response, sizeof(response), "Max accounts reached.\n");
            }
            //UNLOCK(&bank.mutex);
        }
else if (strcmp(command, "start") == 0) {

    char *accountName = strtok(NULL, " ");
    char filename[100];
    snprintf(filename, sizeof(filename), "%s.txt", accountName);

    FILE *fp = fopen(filename, "a");
    Account *acc = findAccount(accountName);
    if (acc) {
        //LOCK(&acc->accountLock);
        if (acc->locked) {
            sleep(1);
            snprintf(response, sizeof(response), "Account is temporarily locked due to incorrect PIN attempts.");
          //  UNLOCK(&acc->accountLock);
        } else if (acc->inSession) {
            sleep(1);
            snprintf(response, sizeof(response), "Account already in session.");
            //UNLOCK(&acc->accountLock);
        } else {
            //UNLOCK(&acc->accountLock);
            int attempts = 0;
            int success = 0;
            while (attempts < 5) {
                usleep(500000);
                char pinPrompt[] = "Enter PIN: ";
                write(clientID, pinPrompt, strlen(pinPrompt));
                ssize_t pinInputSize = socketRead(clientID, input, sizeof(input));
                if (pinInputSize <= 0) {
                    sleep(1);
                    printf("Client disconnected during PIN entry.\n");
                    return NULL;
                }
                input[strcspn(input, "\n")] = 0;
                int pin = atoi(input);

               // LOCK(&acc->accountLock);
                if (acc->locked) {
                    sleep(1);
                    snprintf(response, sizeof(response), "Account is temporarily locked due to incorrect PIN attempts.");
                 // UNLOCK(&acc->accountLock);
                    break;
                } else if (acc->pin == pin) {
                    sem_wait(&feeSem);  // Lock before changing fees to prevent race condition
                    if (acc->vip) {
                        fees = 0;
                    } else {
                        fees = 10;
                    }
                    sem_post(&feeSem);

                    if (acc->firstSessionDone == 0) {
                        acc->firstSessionDone = 1;
                        acc->pinAttempts = 0;
                        acc->inSession = 1;
                        currentAccount = acc;
                        sleep(1);
                        snprintf(response, sizeof(response), "Session started for %s. First session: no transaction fee applied.", accountName);

                        // --- Open account file and append session start time ---
                        if (fp != NULL) {
                            time_t now = time(NULL);
                            struct tm *t = localtime(&now);

                            fprintf(fp, "Session Started On: %02d-%02d-%04d %02d:%02d:%02d\n",
                                    t->tm_mday, t->tm_mon + 1, t->tm_year + 1900,
                                    t->tm_hour, t->tm_min, t->tm_sec);
                            fprintf(fp, "Balance :  %.2f Rs \n", currentAccount->balance);
                            fclose(fp);
                        } else {
                            printf("Error: Could not open account file for %s to append session start.\n", accountName);
                        }
                        // --- End file appending ---

                    } else if (acc->balance >= 10) {
                        acc->balance -= fees;
                          startWrite();  // Writer lock for shared bank balance
                          bankBalance += fees;  // Modify shared bank balance
                          endWrite();    // Release writer lock

                        acc->pinAttempts = 0;
                        acc->inSession = 1;
                        currentAccount = acc;
                        sleep(1);
                        snprintf(response, sizeof(response), "Session started for %s. %.2fRS transaction fee deducted. Remaining balance: %.2f", accountName, fees, acc->balance);

                        if (fp != NULL) {
                            fprintf(fp, "Transaction Fee deducted : %.2f Rs \n",fees);
                            fprintf(fp, "Balance :  %.2f Rs \n", currentAccount->balance);
                            fclose(fp);
                        }
                    } else {
                        acc->inSession = 0;
                        currentAccount = NULL;
                        sleep(1);
                        snprintf(response, sizeof(response), "BANK SERVICE CANNOT BE USED DUE TO INSUFFICIENT FUNDS.");
                        write(clientID, response, strlen(response));
                        acc->locked = 1;
                        pthread_t unlockThread1;
                        pthread_create(&unlockThread1, NULL, unlockAccountAfterTimeout, acc);
                        pthread_detach(unlockThread1);
                        usleep(500000);
                        snprintf(response, sizeof(response), "Insufficient Balance to use Bank Services, Account is now locked.");
                        write(clientID, response, strlen(response));
                        memset(response, 0, sizeof(response));
                        //acc->firstSessionDone = 0;
                    }
                    success = 1;
                   // UNLOCK(&acc->accountLock);
                    break;
                } else {
                    acc->pinAttempts++;
                    attempts++;
                    if (acc->pinAttempts >= 5) {
                        acc->locked = 1;
                        pthread_t unlockThread;
                        pthread_create(&unlockThread, NULL, unlockAccountAfterTimeout, acc);
                        pthread_detach(unlockThread);
                        sleep(1);
                        snprintf(response, sizeof(response), "Too many incorrect PIN attempts. Account is now locked.");
                     //   UNLOCK(&acc->accountLock);
                        break;
                    } else {
                        sleep(1);
                        snprintf(response, sizeof(response), "Incorrect PIN. Attempt %d of 5.\n", acc->pinAttempts);
                        write(clientID, response, strlen(response));
                    }
                }
                //UNLOCK(&acc->accountLock);
            }
            if (!success && !acc->locked) {
                continue;
            }
        }

        if (!acc->inSession && !(acc->locked && acc->pinAttempts >= 5)) {
            write(clientID, response, strlen(response));
        }
    } else {
        sleep(1);
        snprintf(response, sizeof(response), "Account not found.");
        write(clientID, response, strlen(response));
    }
}
else if (strcmp(command, "credit") == 0) {
    if (currentAccount) {
        // Credit in active session
        char *amountStr = strtok(NULL, " ");
        if (amountStr == NULL) {
            sleep(1);
            snprintf(response, sizeof(response), "Please provide amount to credit.");
        } else {
            double amount = atof(amountStr);

            // Check transaction limit before proceeding
            if (amount <= 0 || amount > (currentAccount->vip ? 100000 : 20000)) {
                sleep(1);
                snprintf(response, sizeof(response), "Transaction limit exceeded. Max: %.2f", currentAccount->vip ? 100000.0 : 20000.0);
            } else {
                // Lock account balance before modifying it
                //LOCK(&currentAccount->accountLock);
                currentAccount->balance += amount;  // Modify the account balance
               // UNLOCK(&currentAccount->accountLock);  // Unlock account balance

                // Update shared bank balance using reader-writer lock
                startWrite();  // Writer lock for shared bank balance
                bankBalance -= amount;  // Modify shared bank balance
                endWrite();  // Release writer lock

                sleep(1);
                snprintf(response, sizeof(response), "Amount credited. New balance: %.2f", currentAccount->balance);

                // Log the transaction to file
                char filename[105];
                snprintf(filename, sizeof(filename), "%s.txt", currentAccount->name);

                FILE *fp = fopen(filename, "a");
                if (fp != NULL) {
                    time_t now = time(NULL);
                    struct tm *t = localtime(&now);

                    fprintf(fp, "Credited %.2f Rs on %02d-%02d-%04d %02d:%02d:%02d\n",
                            amount,
                            t->tm_mday, t->tm_mon + 1, t->tm_year + 1900,
                            t->tm_hour, t->tm_min, t->tm_sec);
                    fprintf(fp, "Balance :  %.2f Rs \n", currentAccount->balance);
                    fclose(fp);
                } else {
                    printf("Error: Could not open file %s to log credit transaction.\n", filename);
                }
            }
        }
    } else {
        sleep(1);
        snprintf(response, sizeof(response), "No active session");

        // Not in session: attempt to start session with PIN
        char *accountName = strtok(NULL, " ");
        Account *acc = findAccount(accountName);
        if (acc) {
           // LOCK(&acc->accountLock);
            if (acc->locked) {
                sleep(1);
                snprintf(response, sizeof(response), "Account is temporarily locked due to incorrect PIN attempts.");
             //   UNLOCK(&acc->accountLock);
            } else if (acc->inSession) {
                sleep(1);
                snprintf(response, sizeof(response), "Account already in session.");
               // UNLOCK(&acc->accountLock);
            } else {
                //UNLOCK(&acc->accountLock);
                int attempts = 0;
                while (attempts < 5) {
                    usleep(500000); // 0.5 second
                    char pinPrompt[] = "Enter PIN: ";
                    write(clientID, pinPrompt, strlen(pinPrompt));

                    ssize_t pinInputSize = socketRead(clientID, input, sizeof(input));
                    if (pinInputSize <= 0) {
                      printf("Client disconnected during PIN entry.\n");
                        return NULL;
                    }

                    input[strcspn(input, "\n")] = 0;
                    int pin = atoi(input);

                    //LOCK(&acc->accountLock);
                    if (acc->locked) {
                        sleep(1);
                        snprintf(response, sizeof(response), "Account is temporarily locked due to incorrect PIN attempts.");
                      //  UNLOCK(&acc->accountLock);
                        break;
                    } else if (acc->pin == pin) {
                        acc->pinAttempts = 0;
                        acc->inSession = 1;
                        currentAccount = acc;

                        //UNLOCK(&acc->accountLock);

                        // Ask for amount to credit
                        usleep(500000);
                        char amountPrompt[100] = "Enter Amount to Credit: ";
                        write(clientID, amountPrompt, strlen(amountPrompt));

                        ssize_t amtSize = socketRead(clientID, input, sizeof(input));  
                        if (amtSize <= 0) {
                            printf("Client disconnected during credit input.\n");
                            return NULL;
                        }

                        input[strcspn(input, "\n")] = 0;
                        double amount = atof(input);

                        // Check transaction limit before proceeding
                        if (amount <= 0 || amount > (currentAccount->vip ? 100000 : 20000)) {
                            sleep(1);
                            snprintf(response, sizeof(response), "Transaction limit exceeded. Max: %.2f", currentAccount->vip ? 100000.0 : 20000.0);
                        } else {
                            // Proceed with credit operation
                            LOCK(&currentAccount->accountLock);
                            currentAccount->balance += amount;
                            UNLOCK(&currentAccount->accountLock);

                            // Update shared bank balance using reader-writer lock
                            startWrite();  // Writer lock for shared bank balance
                            bankBalance -= amount;  // Modify shared bank balance
                            endWrite();  // Release writer lock
                            sleep(1);
                            snprintf(response, sizeof(response), "Amount credited. New balance: %.2f", currentAccount->balance);

                            // Log the transaction to file
                            char filename[105];
                            snprintf(filename, sizeof(filename), "%s.txt", currentAccount->name);

                            FILE *fp = fopen(filename, "a");
                            if (fp != NULL) {
                                time_t now = time(NULL);
                                struct tm *t = localtime(&now);

                                fprintf(fp, "Credited %.2f Rs on %02d-%02d-%04d %02d:%02d:%02d\n",
                                        amount,
                                        t->tm_mday, t->tm_mon + 1, t->tm_year + 1900,
                                        t->tm_hour, t->tm_min, t->tm_sec);
                                fprintf(fp, "Balance :  %.2f Rs \n", currentAccount->balance);
                                fclose(fp);
                            } else {
                                printf("Error: Could not open file %s to log credit transaction.\n", filename);
                            }
                        }
                        break;
                    } else {
                        acc->pinAttempts++;
                        if (acc->pinAttempts >= 5) {
                            acc->locked = 1;
                            sleep(1);
                            snprintf(response, sizeof(response), "Too many incorrect attempts. Account is now locked.");
                           // UNLOCK(&acc->accountLock);
                            break;
                        } else {
                        sleep(1);
                            snprintf(response, sizeof(response), "Incorrect PIN. Attempts remaining: %d", 5 - acc->pinAttempts);
                        }
                    }
                   // UNLOCK(&acc->accountLock);
                    attempts++;
                }
            }
        } else {
        sleep(1);
            snprintf(response, sizeof(response), "Account not found.");
        }
        if(acc->inSession==1) acc->inSession = 0;
    }
}

       else if (strcmp(command, "debit") == 0) {
    if (currentAccount) {
        double amount = atof(strtok(NULL, " "));
        if (amount <= 0 || amount > (currentAccount->vip ? 100000 : 20000)) {
            sleep(1);
            snprintf(response, sizeof(response), "Transaction limit exceeded. Max: %.2f", currentAccount->vip ? 100000.0 : 20000.0);
        } else {
            //LOCK(&currentAccount->accountLock);  // Lock account balance before modifying it
            if (amount > currentAccount->balance) {
                sleep(1);
                snprintf(response, sizeof(response), "Insufficient funds.");
            } else {
                currentAccount->balance -= amount;  // Modify account balance
                             startWrite();  // Writer lock for shared bank balance
                bankBalance += amount;  // Modify shared bank balance
                endWrite();    // Release writer lock
                sleep(1);
                snprintf(response, sizeof(response), "Amount debited. New balance: %.2f", currentAccount->balance);

                // Update shared bank balance using reader-writer lock
   

                char filename[105];
                snprintf(filename, sizeof(filename), "%s.txt", currentAccount->name);

                FILE *fp = fopen(filename, "a");
                if (fp != NULL) {
                    time_t now = time(NULL);
                    struct tm *t = localtime(&now);

                    fprintf(fp, "Debited %.2f Rs on %02d-%02d-%04d %02d:%02d:%02d\n",
                            amount,
                            t->tm_mday, t->tm_mon + 1, t->tm_year + 1900,
                            t->tm_hour, t->tm_min, t->tm_sec);
                    fprintf(fp, "Balance :  %.2f Rs \n", currentAccount->balance);
                    fclose(fp);
                } else {
                    printf("Error: Could not open file %s to log debit transaction.\n", filename);
                }
            }
           // UNLOCK(&currentAccount->accountLock);  // Unlock account balance after modification
        }
    } else {
        sleep(1);
        snprintf(response, sizeof(response), "No active session.");
    }
}

else if (strcmp(command, "balance") == 0) {
    if (currentAccount) {
        sleep(1);
        snprintf(response, sizeof(response), "Current balance: %.2f", currentAccount->balance);
    } else {
        sleep(1);
        snprintf(response, sizeof(response), "No active session.");
    }
}

else if (strcmp(command, "bill") == 0) {
    if (currentAccount == NULL) {
        sleep(1);
        snprintf(response, sizeof(response), "No active session. Please start a session first.\n");
        write(clientID, response, strlen(response));
        continue;
    }

    sleep(1);
    snprintf(response, sizeof(response),
             "\n1. Utility Bills\n"
             "2. Entertainment Bills\n"
             "3. Custom Bills\n"
             "Select a category (1/2/3):\n");
    write(clientID, response, strlen(response));

    // Read user's category choice
    ssize_t categoryChoiceSize = socketRead(clientID, input, sizeof(input));
    if (categoryChoiceSize <= 0) {
        break;
    }
    input[strcspn(input, "\n")] = 0;
    int categoryChoice = atoi(input);

    BillCategory *selectedCategory = NULL;
    if (categoryChoice == 1) {
        selectedCategory = &bank.billCategories[0];
    } else if (categoryChoice == 2) {
        selectedCategory = &bank.billCategories[1];
    } else if (categoryChoice == 3) {
        selectedCategory = &bank.billCategories[2];
    } else {
        sleep(1);
        snprintf(response, sizeof(response), "Invalid selection. Please select 1, 2, or 3.\n");
        write(clientID, response, strlen(response));
        continue;
    }
memset(response, 0, sizeof(response));
    sleep(1);
 if (selectedCategory->numBills == 0) {
        snprintf(response, sizeof(response), "No bills available in this category.\n");
    } else {
        for (int i = 0; i < selectedCategory->numBills; i++) {
            snprintf(response + strlen(response), sizeof(response) - strlen(response),
                     "%d. %s | Bill No: %s | Amount: %.2f | Due Date: %s | Consumer No: %s | Status: %s\n",
                     i + 1,
                     selectedCategory->bills[i].billName,
                     selectedCategory->bills[i].billNumber,
                     selectedCategory->bills[i].amount,
                     selectedCategory->bills[i].dueDate,
                     selectedCategory->bills[i].consumerNumber,
                     selectedCategory->bills[i].isPaid ? "Paid" : "Unpaid");
        }
    }

    snprintf(response + strlen(response), sizeof(response) - strlen(response),
             "\nOptions:\n"
             "'add_bill' to add a new bill\n"
             "'pay_now' to pay an existing bill\n"
             "Enter your choice:\n");

    write(clientID, response, strlen(response));
    // User selects an option
    ssize_t optionSize = socketRead(clientID, input, sizeof(input));
    if (optionSize <= 0) {
        break;
    }
    input[strcspn(input, "\n")] = 0;

    if (strcmp(input, "add_bill") == 0) {
        sleep(1);
        // Inside add_bill

        write(clientID, "Enter bill name: ", 17);
        ssize_t billNameSize = socketRead(clientID, input, sizeof(input));
        if (billNameSize <= 0) {
            break;
        }
        input[strcspn(input, "\n")] = 0;
        char tempBillName[100];
        strcpy(tempBillName, input);

        sleep(1);
        write(clientID, "Enter bill number: ", 19);
        ssize_t billNumberSize = socketRead(clientID, input, sizeof(input));
        if (billNumberSize <= 0) {
            break;
        }
        input[strcspn(input, "\n")] = 0;
        char tempBillNumber[100];
        strcpy(tempBillNumber, input);

        sleep(1);
        write(clientID, "Enter payment amount: ", 21);
        ssize_t amountSize = socketRead(clientID, input, sizeof(input));
        if (amountSize <= 0) {
            break;
        }
        double amount = atof(input);

        sleep(1);
        write(clientID, "Enter due date: ", 17);
        ssize_t dueDateSize = socketRead(clientID, input, sizeof(input));
        if (dueDateSize <= 0) {
            break;
        }
        input[strcspn(input, "\n")] = 0;
        char tempDueDate[100];
        strcpy(tempDueDate, input);

        sleep(1);
        write(clientID, "Enter consumer number: ", 23);
        ssize_t consumerNumberSize = socketRead(clientID, input, sizeof(input));
        if (consumerNumberSize <= 0) {
            break;
        }
        input[strcspn(input, "\n")] = 0;
        char tempConsumerNumber[100];
        strcpy(tempConsumerNumber, input);

        // Now, finally store into the bank's data structures
        LOCK(&bank.mutex);
        Bill *newBill = &selectedCategory->bills[selectedCategory->numBills];
        strcpy(newBill->billName, tempBillName);
        strcpy(newBill->billNumber, tempBillNumber);
        newBill->amount = amount;
        strcpy(newBill->dueDate, tempDueDate);
        strcpy(newBill->consumerNumber, tempConsumerNumber);
        selectedCategory->numBills++;
        newBill->isPaid = 0;  // Mark new bills as unpaid
        UNLOCK(&bank.mutex);

        sleep(1);
        snprintf(response, sizeof(response), "Bill added successfully.\n");
        write(clientID, response, strlen(response));
        memset(response, 0, sizeof(response));

    } else if (strcmp(input, "pay_now") == 0) {
        sleep(1);
        write(clientID, "Enter bill number to pay: ", 25);
        ssize_t billNoSize = socketRead(clientID, input, sizeof(input));
        if (billNoSize <= 0) {
            break;  // Only break if actually disconnected
        }
        input[strcspn(input, "\n")] = 0;

        int found = -1;
        for (int i = 0; i < selectedCategory->numBills; i++) {
            if (strcmp(selectedCategory->bills[i].billNumber, input) == 0) {
                found = i;
                break;
            }
        }

        if (found != -1) {
            Bill *bill = &selectedCategory->bills[found];
            if (bill->isPaid) {
                sleep(1);
                snprintf(response, sizeof(response), "BILL ALREADY PAID.\n");
                write(clientID, response, strlen(response));
                memset(response, 0, sizeof(response));
                continue;  // Skip further processing
            }

            if (currentAccount->balance >= bill->amount) {
                LOCK(&currentAccount->accountLock);
                currentAccount->balance -= bill->amount;
                bill->isPaid = 1;
                UNLOCK(&currentAccount->accountLock);
                startWrite();  // Writer lock for shared bank balance
                bankBalance += bill->amount;  // Modify shared bank balance
                endWrite();    // Release writer lock

                sleep(1);
                snprintf(response, sizeof(response),
                         "Bill paid successfully. Amount deducted: %.2f. New balance: %.2f.\n",
                         bill->amount, currentAccount->balance); // <-- FIXED missing ;
                write(clientID, response, strlen(response));
                memset(response, 0, sizeof(response));
                  char filename[105];
            snprintf(filename, sizeof(filename), "%s.txt", currentAccount->name);

            FILE *fp = fopen(filename, "a");  // Open in append mode
            if (fp != NULL) {
                time_t now = time(NULL);
                struct tm *t = localtime(&now);

                fprintf(fp, "%s Bill Paid at: %02d-%02d-%04d %02d:%02d:%02d\n", 
                selectedCategory->bills[found].billName, t->tm_mday, t->tm_mon + 1, t->tm_year + 1900,
                        t->tm_hour, t->tm_min, t->tm_sec);
                fprintf(fp, "Balance :  %.2f Rs \n",currentAccount->balance);
                fclose(fp);
            } else {
                printf("Error: Could not open account file for %s to append VIP info.\n", currentAccount->name);
            }

            } else {
                sleep(1);
                snprintf(response, sizeof(response), "Insufficient funds to pay the bill.\n");
                write(clientID, response, strlen(response));
                memset(response, 0, sizeof(response));
            }
        } else {
            sleep(1);
            snprintf(response, sizeof(response), "No bill found with the entered bill number.\n");
            write(clientID, response, strlen(response));
            memset(response, 0, sizeof(response));
        }
    } else {
        sleep(1);
        snprintf(response, sizeof(response), "Invalid option.\n");
        write(clientID, response, strlen(response));
        memset(response, 0, sizeof(response));
    }
}
else if (strcmp(command, "log") == 0) {
    if (currentAccount) {
        char filename[105];
        snprintf(filename, sizeof(filename), "%s.txt", currentAccount->name);

        FILE *fp = fopen(filename, "r");  // Open in read mode
        if (fp != NULL) {
            char line[256];
            while (fgets(line, sizeof(line), fp)) {
                // Send each line to the client
                write(clientID, line, strlen(line));
                usleep(50000);  
            }
            fclose(fp);
            sleep(1);
            snprintf(response, sizeof(response), "\n--- End of Transaction Log ---\n");
        } else {
            sleep(1);
            snprintf(response, sizeof(response), "No transaction log available.");
        }
    } else {
        sleep(1);
        snprintf(response, sizeof(response), "No active session.");
    }
}

else if (strcmp(command, "vip") == 0) {
    if (currentAccount) {
       // LOCK(&currentAccount->accountLock);
        char temp[256];

        if (currentAccount->vip) {
            sprintf(response,
                    "VIP Benefits:\n"
                    "- No 10Rs session start fee\n"
                    "- 100,000Rs transaction limit (credit/debit)\n"
                    "- Upgrade with command: vip (100Rs one-time fee)\n"
                    "--------------------------\n");
            sprintf(temp, "You are already a VIP user.");
            strcat(response, temp);
        } else if (currentAccount->balance >= 100) {
            currentAccount->balance -= 100;
            currentAccount->vip = 1;
              startWrite();  // Writer lock for shared bank balance
              bankBalance += 100 ;  // Modify shared bank balance
              endWrite();    // Release writer lock

            sleep(1);
            sprintf(response,
                    "VIP Benefits:\n"
                    "- No 10Rs session start fee\n"
                    "- 100,000Rs transaction limit (credit/debit)\n"
                    "- Upgrade with command: vip (100Rs one-time fee)\n"
                    "--------------------------\n");
            sprintf(temp, "Congratulations! You are now a VIP user. 100Rs has been deducted.");
            strcat(response, temp);

            // --- Corrected file handling ---
            char filename[105];
            snprintf(filename, sizeof(filename), "%s.txt", currentAccount->name);

            FILE *fp = fopen(filename, "a");  // Open in append mode
            if (fp != NULL) {
                time_t now = time(NULL);
                struct tm *t = localtime(&now);

                fprintf(fp, "VIP Member since: %02d-%02d-%04d %02d:%02d:%02d\n",
                        t->tm_mday, t->tm_mon + 1, t->tm_year + 1900,
                        t->tm_hour, t->tm_min, t->tm_sec);

                fclose(fp);
            } else {
                printf("Error: Could not open account file for %s to append VIP info.\n", currentAccount->name);
            }
            // --- End file handling ---

        } else {
            sleep(1);
            sprintf(response,
                    "VIP Benefits:\n"
                    "- No 10Rs session start fee\n"
                    "- 100,000Rs transaction limit (credit/debit)\n"
                    "- Upgrade with command: vip (100Rs one-time fee)\n"
                    "--------------------------\n");
            sprintf(temp, "Insufficient balance to become a VIP. 100Rs required.");
            strcat(response, temp);
        }
      //  UNLOCK(&currentAccount->accountLock);
    } else {
        sleep(1);
        sprintf(response,
                "VIP Benefits:\n"
                "- No 10Rs session start fee\n"
                "- 100,000Rs transaction limit (credit/debit)\n"
                "- Upgrade with command: vip (100Rs one-time fee)\n"
                "--------------------------\n"
                "No active session.");
    }
}


        else if (strcmp(command, "finish") == 0) {
            if (currentAccount) {
                             char filename[120];
            snprintf(filename, sizeof(filename), "%s.txt", currentAccount->name);

            FILE *fp = fopen(filename, "a");  // Open in append mode
            if (fp != NULL) {
                time_t now = time(NULL);
                struct tm *t = localtime(&now);

                fprintf(fp, "Session Finished on : %02d-%02d-%04d %02d:%02d:%02d\n",
                        t->tm_mday, t->tm_mon + 1, t->tm_year + 1900,
                        t->tm_hour, t->tm_min, t->tm_sec);

                fclose(fp);
                } else {
                    printf("Error: Could not open account file for %s to append session start.\n", currentAccount->name);
                }
                currentAccount->inSession = 0;
                currentAccount = NULL;
                sleep(1);
                snprintf(response, sizeof(response), "Session finished.");
        
                
            } else {
                sleep(1);
                snprintf(response, sizeof(response), "No active session.");
            }
        }

        else if (strcmp(command, "exit") == 0) {
            snprintf(response, sizeof(response), "Closing connection...");
            write(clientID, response, strlen(response));
            break;
        }

        else {
            sleep(1);
            snprintf(response, sizeof(response), "Unknown command.");
        }

        write(clientID, response, strlen(response));
    }

    printf("Client Disconnected.\n");
    close(clientID);
    return NULL;
}

void *printBankStatus(void *arg) {
    while (1) {
        sleep(4);
        printf("\n--- Bank Account Status ---\n");
        startRead();
        printf("Bank total balance = %.2f\n", bankBalance);
        endRead();

        LOCK(&bank.mutex);
        for (int i = 0; i < bank.numAccounts; i++) {
            LOCK(&bank.accounts[i].accountLock);
      
            printf("Account: %s | Balance: %.2f | %s | %s\n",
                   bank.accounts[i].name,
                   bank.accounts[i].balance,
                   bank.accounts[i].inSession ? "IN SERVICE" : "AVAILABLE",
                   bank.accounts[i].locked ? "LOCKED" : "UNLOCKED");
            UNLOCK(&bank.accounts[i].accountLock);
        }
        UNLOCK(&bank.mutex);
        printf("---------------------------\n");
    }
    return NULL;
}


int main() {
    struct sockaddr_in serverAddr, clientAddr;  // Structures for server and client addresses
    socklen_t clientLen = sizeof(clientAddr);   // Length of the client address
    pthread_t threadID;                         // Thread ID for handling each client
    pthread_t monitorThread;                    // Thread ID for the bank monitor thread
    struct in_addr clientIpBin;                 // To receive client IP in binary format via UDP
    char clientIpStr[INET_ADDRSTRLEN];          // To store client IP in string format
    int udpSocket;                              // UDP socket descriptor

    // Initialize semaphores
    if (sem_init(&feeSem, 0, 1) != 0) {
        perror("Semaphore initialization failed");
        exit(1);
    }
    sem_init(&rw_mutex, 0, 1);          // Reader-writer semaphore
    sem_init(&reader_mutex, 0, 1);      // Reader count semaphore

    // ----------- Step 1: Receive client IP over UDP -----------
    udpSocket = socket(AF_INET, SOCK_DGRAM, 0);  // Create UDP socket
    if (udpSocket < 0) {
        perror("UDP socket creation failed");
        exit(1);
    }

    // Setup UDP server address (for IP reception)
    memset(&serverAddr, 0, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;    // Accept connections from any IP
    serverAddr.sin_port = htons(PORT);          // Use defined PORT

    // Bind UDP socket to receive from client
    if (bind(udpSocket, (struct sockaddr *)&serverAddr, sizeof(serverAddr)) < 0) {
        perror("UDP bind failed");
        close(udpSocket);
        exit(1);
    }

    printf("Waiting for client IP via UDP...\n");

    // Receive binary IP from client
    if (recvfrom(udpSocket, &clientIpBin, sizeof(clientIpBin), 0, (struct sockaddr *)&clientAddr, &clientLen) < 0) {
        perror("Failed to receive client IP");
        close(udpSocket);
        exit(1);
    }

    // Convert received binary IP to string format
    inet_ntop(AF_INET, &clientIpBin, clientIpStr, sizeof(clientIpStr));
    printf("Received client IP: %s\n", clientIpStr);

    close(udpSocket); // Close UDP socket after receiving IP

    // ---------- Step 2: Setup TCP socket and accept clients ----------
    serverSocket = socket(AF_INET, SOCK_STREAM, 0);  // Create TCP socket
    if (serverSocket < 0) {
        perror("Socket creation failed");
        exit(1);
    }

    // Allow immediate reuse of port after server restarts
    int opt = 1;
    setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // Bind TCP socket to server address
    if (bind(serverSocket, (struct sockaddr *)&serverAddr, sizeof(serverAddr)) < 0) {
        perror("TCP Bind failed");
        close(serverSocket);
        exit(1);
    }

    // Start listening for TCP connections
    if (listen(serverSocket, 5) < 0) {
        perror("Listen failed");
        close(serverSocket);
        exit(1);
    }

    printf("Bank Server listening on port %d...\n", PORT);

    // Start monitor thread for periodic account status printing
    pthread_create(&monitorThread, NULL, printBankStatus, NULL);
    pthread_detach(monitorThread);  // No need to join this background thread

    // Loop to accept and handle clients
    while (1) {
        int *newSocket = malloc(sizeof(int));  // Allocate space for client socket
        if (newSocket == NULL) {
            perror("Malloc failed");
            continue;
        }

        // Accept a new client connection
        *newSocket = accept(serverSocket, (struct sockaddr *)&clientAddr, &clientLen);
        if (*newSocket < 0) {
            perror("Accept failed");
            free(newSocket);
            continue;
        }

        // Print connected client's IP
        char connectedIp[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &clientAddr.sin_addr, connectedIp, sizeof(connectedIp));
        printf("Client connected from IP: %s\n", connectedIp);

        // Optional: Validate that IP matches what was received over UDP
        if (strcmp(connectedIp, clientIpStr) != 0) {
            printf("Warning: Connected IP does not match UDP received IP!\n");
            // Optionally reject: close(*newSocket); free(newSocket); continue;
        }

        // Create a detached thread to handle the client
        pthread_create(&threadID, NULL, socketService, newSocket);
        pthread_detach(threadID);  // Automatically reclaim resources when thread exits
    }

    // Cleanup (won't be reached under normal operation)
    close(serverSocket);
    sem_destroy(&feeSem);
    sem_destroy(&rw_mutex);
    sem_destroy(&reader_mutex);

    return 0;
}

