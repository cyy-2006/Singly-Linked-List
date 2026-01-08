#include <stdio.h>
#include <stdlib.h>

typedef struct Node {
    int data;
    struct Node *next;
} Node;

Node* createNode(int data) {
    Node *newNode = (Node*)malloc(sizeof(Node));
    if (!newNode) exit(1);
    newNode->data = data;
    newNode->next = NULL;
    return newNode;
}

void insertAtHead(Node **head, int data) {
    Node *newNode = createNode(data);
    newNode->next = *head;
    *head = newNode;
    printf("INSERT_HEAD %d\n", data); fflush(stdout);
}

void insertAtTail(Node **head, int data) {
    Node *newNode = createNode(data);
    if (!*head) {
        *head = newNode;
        printf("INSERT_TAIL %d\n", data); fflush(stdout);
        return;
    }
    Node *temp = *head;
    while (temp->next) temp = temp->next;
    temp->next = newNode;
    printf("INSERT_TAIL %d\n", data); fflush(stdout);
}


void deleteNode(Node **head, int key) {
    Node *temp = *head, *prev = NULL;

    while (temp && temp->data != key) {
        prev = temp;
        temp = temp->next;
    }

    if (!temp) return;

    if (!prev) {
        *head = temp->next;
    } else {
        prev->next = temp->next;
    }

    printf("DELETE %d\n", key); fflush(stdout);
    free(temp);
}

void findNode(Node *head, int key) {
    printf("FIND %d\n", key); fflush(stdout);
    Node *curr = head;
    while (curr) {
        if (curr->data == key) {
            break;
        }
        curr = curr->next;
        printf("NEXT %d\n", key); fflush(stdout);
    }
}

void freeList(Node **head) {
    Node *temp;
    while (*head) {
        temp = *head;
        *head = (*head)->next;
        free(temp);
    }
}

int main() {
    Node *head = NULL;

    insertAtHead(&head, 10);
    insertAtTail(&head, 20);
    insertAtHead(&head, 30);

    deleteNode(&head, 20);

    insertAtTail(&head, 40);
    insertAtTail(&head, 50);
    insertAtHead(&head, 90);
    deleteNode(&head, 30);

    findNode(head, 10);
    findNode(head, 50);
    findNode(head, 99);

    freeList(&head);
    return 0;
}
