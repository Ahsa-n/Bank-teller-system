
CC = gcc
CFLAGS = -Wall -pthread -ggdb
LDFLAGS = -pthread

all: BankServer BankClient

BankServer: BankServer.o
	$(CC) $(CFLAGS) BankServer.o -o BankServer $(LDFLAGS)

BankClient: BankClient.o
	$(CC) $(CFLAGS) BankClient.o -o BankClient $(LDFLAGS)

BankServer.o: BankServer.c
	$(CC) $(CFLAGS) -c BankServer.c

BankClient.o: BankClient.c
	$(CC) $(CFLAGS) -c BankClient.c

clean:
	rm -f *.o BankServer BankClient
