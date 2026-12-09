zsxewes#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define CATALOG_FILE "products_catalog.dat"
#define LOW_STOCK_THRESHOLD 5   // warn when stock is less than this
#define RECENT_SIZE 5           // capacity of the circular queue

// ==========================================
// DATA STRUCTURES
// ==========================================

// 1. Core Product Structure
typedef struct Product {
    int id;
    char name[50];
    float price;
    int stock;
} Product;

// 2. Doubly Linked List Node (Master Storage)
typedef struct DLLNode {
    Product data;
    struct DLLNode *prev;
    struct DLLNode *next;
} DLLNode;

// 3. Binary Search Tree Node (Holds pointer to DLLNode to avoid duplicate data)
typedef struct BSTNode {
    DLLNode *prodNode;
    struct BSTNode *left;
    struct BSTNode *right;
} BSTNode;

// Global Pointers for Catalog Structures
DLLNode *head = NULL;
DLLNode *tail = NULL;
BSTNode *idRoot = NULL;
BSTNode *priceRoot = NULL;

// Forward declarations
int addProductInternal(int id, const char *name, float price, int stock);
void saveCatalogToFile();
void addStock(int id, int qty);
void removeStock(int id, int qty);
void removeFromRecent(int id);
void warnIfLowStock(DLLNode *n);

// ==========================================
// UTILITY & FORMATTING HELPERS
// ==========================================

void clearInputBuffer() {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

// Reads one line into buf. Extra characters that do not fit are discarded.
// Returns 1 if the input had to be shortened, otherwise 0.
int readLine(char *buf, int size) {
    int c, extra = 0;
    if (fgets(buf, size, stdin) == NULL) {
        buf[0] = '\0';
        return 0;
    }
    if (strchr(buf, '\n') != NULL) {
        buf[strcspn(buf, "\n")] = '\0';
        return 0;
    }
    while ((c = getchar()) != '\n' && c != EOF) extra = 1;
    return extra;
}

int containsIgnoreCase(const char *str, const char *substr) {
    char s1[50], s2[50];
    int i;
    for (i = 0; str[i] && i < 49; i++) s1[i] = tolower((unsigned char)str[i]);
    s1[i] = '\0';
    for (i = 0; substr[i] && i < 49; i++) s2[i] = tolower((unsigned char)substr[i]);
    s2[i] = '\0';
    return strstr(s1, s2) != NULL;
}

void printProduct(Product p) {
    printf("| %-5d | %-24s | Rs. %-8.2f | %-5d |\n", p.id, p.name, p.price, p.stock);
}

void printTableHeader() {
    printf("+-------+--------------------------+--------------+-------+\n");
    printf("| ID    | Product Name             | Price        | Stock |\n");
    printf("+-------+--------------------------+--------------+-------+\n");
}

void printTableFooter() {
    printf("+-------+--------------------------+--------------+-------+\n");
}

// ==========================================
// DOUBLY LINKED LIST OPERATIONS
// ==========================================

DLLNode* insertDLL(Product p) {
    DLLNode *newNode = (DLLNode*)malloc(sizeof(DLLNode));
    if (newNode == NULL) {
        printf("\n[Error] Memory allocation failed!\n");
        exit(1);
    }
    newNode->data = p;
    newNode->prev = tail;
    newNode->next = NULL;

    if (head == NULL) {
        head = tail = newNode;
    } else {
        tail->next = newNode;
        tail = newNode;
    }
    return newNode;
}

void deleteDLLNode(DLLNode *target) {
    if (target == NULL) return;
    if (target->prev != NULL) target->prev->next = target->next;
    else head = target->next;

    if (target->next != NULL) target->next->prev = target->prev;
    else tail = target->prev;

    free(target);
}

// ==========================================
// BST OPERATIONS (INDEXED BY PRODUCT ID)
// ==========================================

BSTNode* createBSTNode(DLLNode *pNode) {
    BSTNode *node = (BSTNode*)malloc(sizeof(BSTNode));
    if (node == NULL) {
        printf("\n[Error] Memory allocation failed!\n");
        exit(1);
    }
    node->prodNode = pNode;
    node->left = node->right = NULL;
    return node;
}

BSTNode* insertIDBST(BSTNode *root, DLLNode *pNode) {
    if (root == NULL) return createBSTNode(pNode);
    if (pNode->data.id < root->prodNode->data.id)
        root->left = insertIDBST(root->left, pNode);
    else if (pNode->data.id > root->prodNode->data.id)
        root->right = insertIDBST(root->right, pNode);
    return root;
}

DLLNode* searchByID(BSTNode *root, int id) {
    if (root == NULL) return NULL;
    if (id == root->prodNode->data.id) return root->prodNode;
    if (id < root->prodNode->data.id) return searchByID(root->left, id);
    return searchByID(root->right, id);
}

BSTNode* findMin(BSTNode *root) {
    while (root && root->left != NULL) root = root->left;
    return root;
}

BSTNode* deleteIDBST(BSTNode *root, int id) {
    if (root == NULL) return NULL;
    if (id < root->prodNode->data.id) {
        root->left = deleteIDBST(root->left, id);
    } else if (id > root->prodNode->data.id) {
        root->right = deleteIDBST(root->right, id);
    } else {
        if (root->left == NULL) {
            BSTNode *temp = root->right;
            free(root);
            return temp;
        } else if (root->right == NULL) {
            BSTNode *temp = root->left;
            free(root);
            return temp;
        }
        BSTNode *temp = findMin(root->right);
        root->prodNode = temp->prodNode;
        root->right = deleteIDBST(root->right, temp->prodNode->data.id);
    }
    return root;
}

// ==========================================
// BST OPERATIONS (INDEXED BY PRICE)
// ==========================================

BSTNode* insertPriceBST(BSTNode *root, DLLNode *pNode) {
    if (root == NULL) return createBSTNode(pNode);
    if (pNode->data.price < root->prodNode->data.price)
        root->left = insertPriceBST(root->left, pNode);
    else
        root->right = insertPriceBST(root->right, pNode);
    return root;
}

BSTNode* deletePriceBSTNode(BSTNode *root, DLLNode *target, float priceKey) {
    if (root == NULL) return NULL;
    if (priceKey < root->prodNode->data.price) {
        root->left = deletePriceBSTNode(root->left, target, priceKey);
    } else if (priceKey > root->prodNode->data.price) {
        root->right = deletePriceBSTNode(root->right, target, priceKey);
    } else {
        if (root->prodNode != target) {
            root->right = deletePriceBSTNode(root->right, target, priceKey);
        } else {
            if (root->left == NULL) {
                BSTNode *temp = root->right;
                free(root);
                return temp;
            } else if (root->right == NULL) {
                BSTNode *temp = root->left;
                free(root);
                return temp;
            }
            BSTNode *temp = findMin(root->right);
            root->prodNode = temp->prodNode;
            root->right = deletePriceBSTNode(root->right, temp->prodNode, temp->prodNode->data.price);
        }
    }
    return root;
}

BSTNode* deletePriceBST(BSTNode *root, DLLNode *target) {
    if (target == NULL) return root;
    return deletePriceBSTNode(root, target, target->data.price);
}

void sortPriceAscending(BSTNode *root) {
    if (root == NULL) return;
    sortPriceAscending(root->left);
    printProduct(root->prodNode->data);
    sortPriceAscending(root->right);
}

void sortPriceDescending(BSTNode *root) {
    if (root == NULL) return;
    sortPriceDescending(root->right);
    printProduct(root->prodNode->data);
    sortPriceDescending(root->left);
}

void displayInPriceRange(BSTNode *root, float minP, float maxP, int *foundCount) {
    if (root == NULL) return;

    if (root->prodNode->data.price > minP)
        displayInPriceRange(root->left, minP, maxP, foundCount);

    if (root->prodNode->data.price >= minP && root->prodNode->data.price <= maxP) {
        printProduct(root->prodNode->data);
        (*foundCount)++;
    }

    if (root->prodNode->data.price <= maxP)
        displayInPriceRange(root->right, minP, maxP, foundCount);
}

// ==========================================
// CIRCULAR QUEUE (RECENTLY SEARCHED / VIEWED)
// ==========================================
// Fixed-size array used as a circular queue of product IDs.
// Oldest entry is at 'recentFront'; newest is at (recentFront + recentCount - 1).
// When the queue is full, enqueuing a new ID overwrites the oldest one.
// IDs are stored (not pointers) so a removed product can never leave a dangling pointer.

int recentQueue[RECENT_SIZE];
int recentFront = 0;
int recentCount = 0;

// Removes an ID from the queue if present (used to avoid duplicates and when a product is deleted)
void removeFromRecent(int id) {
    int found = -1;
    for (int i = 0; i < recentCount; i++) {
        if (recentQueue[(recentFront + i) % RECENT_SIZE] == id) {
            found = i;
            break;
        }
    }
    if (found == -1) return;

    // Shift newer entries one step towards the front to close the gap
    for (int i = found; i < recentCount - 1; i++) {
        recentQueue[(recentFront + i) % RECENT_SIZE] =
            recentQueue[(recentFront + i + 1) % RECENT_SIZE];
    }
    recentCount--;
}

// Enqueue: the product becomes the newest entry (moves to newest if already present)
void recordRecentlyViewed(int id) {
    removeFromRecent(id);

    if (recentCount == RECENT_SIZE) {
        // Queue full: drop the oldest entry (its slot is reused by the new one)
        recentFront = (recentFront + 1) % RECENT_SIZE;
        recentCount--;
    }
    int rear = (recentFront + recentCount) % RECENT_SIZE;
    recentQueue[rear] = id;
    recentCount++;
}

// Shows newest first. Used only by the user portal.
void displayRecentlyViewed() {
    if (recentCount == 0) {
        printf("\nNo recently searched/viewed products yet.\n");
        return;
    }
    printf("\n--- Recently Searched / Viewed Products (newest first) ---\n");
    printTableHeader();

    for (int i = recentCount - 1; i >= 0; i--) {
        int idx = (recentFront + i) % RECENT_SIZE;
        DLLNode *n = searchByID(idRoot, recentQueue[idx]);
        if (n == NULL) continue;
        printProduct(n->data);
    }
    printTableFooter();
}

// ==========================================
// LOW STOCK WARNING (LINEAR SEARCH)
// ==========================================

// Warning for a single product (called right after its stock changes)
void warnIfLowStock(DLLNode *n) {
    if (n == NULL || n->data.stock >= LOW_STOCK_THRESHOLD) return;
    if (n->data.stock == 0)
        printf("[LOW STOCK WARNING] '%s' (ID: %d) is OUT OF STOCK!\n", n->data.name, n->data.id);
    else
        printf("[LOW STOCK WARNING] '%s' (ID: %d) has only %d unit(s) left!\n",
               n->data.name, n->data.id, n->data.stock);
}

// Linear search over the whole list for products with stock < LOW_STOCK_THRESHOLD
void showLowStockWarning(int showIfNone) {
    DLLNode *curr = head;
    int count = 0;
    while (curr != NULL) {
        if (curr->data.stock < LOW_STOCK_THRESHOLD) {
            if (count == 0) {
                printf("\n[LOW STOCK WARNING] Products with stock less than %d:\n", LOW_STOCK_THRESHOLD);
                printTableHeader();
            }
            printProduct(curr->data);
            count++;
        }
        curr = curr->next;
    }
    if (count > 0) printTableFooter();
    else if (showIfNone) printf("\nNo products are low on stock.\n");
}

// ==========================================
// FILE PERSISTENCE OPERATIONS
// ==========================================

void saveCatalogToFile() {
    FILE *fp = fopen(CATALOG_FILE, "wb");
    if (fp == NULL) {
        printf("\n[Warning] Could not save catalog to '%s'.\n", CATALOG_FILE);
        return;
    }

    int count = 0;
    DLLNode *curr = head;
    while (curr != NULL) {
        count++;
        curr = curr->next;
    }

    fwrite(&count, sizeof(int), 1, fp);
    curr = head;
    while (curr != NULL) {
        fwrite(&(curr->data), sizeof(Product), 1, fp);
        curr = curr->next;
    }

    fclose(fp);
}

void seedDefaultCatalog() {
    addProductInternal(104, "Wireless Mouse", 799.00, 25);
    addProductInternal(101, "Mechanical Keyboard", 2499.00, 12);
    addProductInternal(108, "USB-C Hub", 1299.00, 18);
    addProductInternal(102, "Laptop Stand", 899.00, 30);
    addProductInternal(105, "Noise Cancel Headphones", 4999.00, 8);
    addProductInternal(103, "Gaming Mousepad", 499.00, 40);
    saveCatalogToFile();
}

void loadCatalogFromFile() {
    FILE *fp = fopen(CATALOG_FILE, "rb");
    if (fp == NULL) {
        seedDefaultCatalog();
        return;
    }

    int count = 0;
    if (fread(&count, sizeof(int), 1, fp) != 1 || count < 0) {
        fclose(fp);
        seedDefaultCatalog();
        return;
    }

    for (int i = 0; i < count; i++) {
        Product p;
        if (fread(&p, sizeof(Product), 1, fp) == 1) {
            p.name[49] = '\0';
            addProductInternal(p.id, p.name, p.price, p.stock);
        }
    }

    fclose(fp);
}

// ==========================================
// COMBINED CATALOG OPERATIONS
// ==========================================

int addProductInternal(int id, const char *name, float price, int stock) {
    if (searchByID(idRoot, id) != NULL) {
        return 0;
    }
    Product p;
    p.id = id;
    strncpy(p.name, name, 49);
    p.name[49] = '\0';
    p.price = price;
    p.stock = stock;

    DLLNode *newNode = insertDLL(p);
    idRoot = insertIDBST(idRoot, newNode);
    priceRoot = insertPriceBST(priceRoot, newNode);
    return 1;
}

void handleAddProduct() {
    int id, stock;
    char name[50];
    float price;

    printf("Enter Product ID: ");
    if (scanf("%d", &id) != 1 || id <= 0) {
        clearInputBuffer();
        printf("Invalid ID. Must be a positive integer.\n");
        return;
    }

    DLLNode *existing = searchByID(idRoot, id);
    if (existing != NULL) {
        clearInputBuffer();
        printf("\n[Exists] Product ID %d already exists ('%s'). Use 'Update Stock' to change its stock.\n",
               existing->data.id, existing->data.name);
        return;
    }

    clearInputBuffer();
    printf("Enter Product Name: ");
    if (readLine(name, sizeof(name)))
        printf("[Note] Name too long; shortened to 49 characters.\n");
    if (strlen(name) == 0) {
        printf("Product name cannot be empty.\n");
        return;
    }
    printf("Enter Price (Rs.): ");
    if (scanf("%f", &price) != 1 || price < 0) {
        clearInputBuffer();
        printf("Invalid price.\n");
        return;
    }
    printf("Enter Stock Quantity: ");
    if (scanf("%d", &stock) != 1 || stock < 0) {
        clearInputBuffer();
        printf("Invalid stock quantity.\n");
        return;
    }

    if (addProductInternal(id, name, price, stock)) {
        saveCatalogToFile();
        printf("[Success] Product added and saved.\n");
        warnIfLowStock(searchByID(idRoot, id));
    }
}

void handleUpdateStock() {
    int id, option, qty;

    printf("Enter Product ID: ");
    if (scanf("%d", &id) != 1) {
        clearInputBuffer();
        printf("Invalid ID.\n");
        return;
    }

    DLLNode *target = searchByID(idRoot, id);
    if (target == NULL) {
        clearInputBuffer();
        printf("\n[Not Found] No product with ID %d.\n", id);
        return;
    }

    printf("Product: '%s' (Current Stock: %d)\n", target->data.name, target->data.stock);
    printf("1. Add Stock\n");
    printf("2. Remove Stock\n");
    printf("Enter option: ");
    if (scanf("%d", &option) != 1 || (option != 1 && option != 2)) {
        clearInputBuffer();
        printf("Invalid option. Stock update cancelled.\n");
        return;
    }
    printf("Enter Quantity to %s: ", option == 1 ? "Add" : "Remove");
    if (scanf("%d", &qty) != 1) {
        clearInputBuffer();
        printf("Invalid quantity.\n");
        return;
    }

    if (option == 1) addStock(id, qty);
    else removeStock(id, qty);
}

void removeProduct(int id) {
    DLLNode *target = searchByID(idRoot, id);
    if (target == NULL) {
        printf("\n[Not Found] No product with ID %d.\n", id);
        return;
    }
    printf("\n[Removed] %s (ID: %d)\n", target->data.name, target->data.id);
    idRoot = deleteIDBST(idRoot, id);
    priceRoot = deletePriceBST(priceRoot, target);
    removeFromRecent(id);
    deleteDLLNode(target);
    saveCatalogToFile();
}

void addStock(int id, int qty) {
    DLLNode *target = searchByID(idRoot, id);
    if (target == NULL) {
        printf("\n[Not Found] No product with ID %d.\n", id);
        return;
    }
    if (qty <= 0) {
        printf("\n[Error] Quantity to add must be greater than 0.\n");
        return;
    }
    target->data.stock += qty;
    saveCatalogToFile();
    printf("\n[Stock Updated] Added %d units to '%s' (ID: %d). New stock: %d\n",
           qty, target->data.name, target->data.id, target->data.stock);
}

void removeStock(int id, int qty) {
    DLLNode *target = searchByID(idRoot, id);
    if (target == NULL) {
        printf("\n[Not Found] No product with ID %d.\n", id);
        return;
    }
    if (qty <= 0) {
        printf("\n[Error] Quantity to remove must be greater than 0.\n");
        return;
    }
    if (qty > target->data.stock) {
        printf("\n[Error] Insufficient stock! Available stock for '%s': %d\n",
               target->data.name, target->data.stock);
        return;
    }
    target->data.stock -= qty;
    saveCatalogToFile();
    printf("\n[Stock Updated] Removed %d units from '%s' (ID: %d). Remaining stock: %d\n",
           qty, target->data.name, target->data.id, target->data.stock);
    warnIfLowStock(target);
}

void changePrice(int id, float newPrice) {
    DLLNode *target = searchByID(idRoot, id);
    if (target == NULL) {
        printf("\n[Not Found] No product with ID %d.\n", id);
        return;
    }
    if (newPrice < 0) {
        printf("\n[Error] Price cannot be negative.\n");
        return;
    }

    float oldPrice = target->data.price;
    priceRoot = deletePriceBSTNode(priceRoot, target, oldPrice);
    target->data.price = newPrice;
    priceRoot = insertPriceBST(priceRoot, target);
    saveCatalogToFile();

    printf("\n[Price Updated] '%s' (ID: %d) price changed from Rs. %.2f to Rs. %.2f\n",
           target->data.name, target->data.id, oldPrice, newPrice);
}

// saveRecent: 1 for the user portal, 0 for the admin portal
void searchByName(const char *query, int saveRecent) {
    DLLNode *curr = head;
    int count = 0;
    printTableHeader();
    while (curr != NULL) {
        if (containsIgnoreCase(curr->data.name, query)) {
            printProduct(curr->data);
            if (saveRecent) recordRecentlyViewed(curr->data.id);
            count++;
        }
        curr = curr->next;
    }
    if (count == 0) printf("| No matching products found.                             |\n");
    printTableFooter();
}

void sortByPriceMenu() {
    if (priceRoot == NULL) {
        printf("\nCatalog is empty.\n");
        return;
    }
    int order;
    printf("Select Sort Order:\n");
    printf("1. Low to High (Ascending)\n");
    printf("2. High to Low (Descending)\n");
    printf("Enter order: ");
    if (scanf("%d", &order) != 1 || (order != 1 && order != 2)) {
        clearInputBuffer();
        printf("Invalid selection. Showing Low to High by default.\n");
        order = 1;
    }

    printTableHeader();
    if (order == 2) {
        sortPriceDescending(priceRoot);
    } else {
        sortPriceAscending(priceRoot);
    }
    printTableFooter();
}

void displayAllProducts() {
    DLLNode *curr = head;
    if (curr == NULL) {
        printf("\nCatalog is empty.\n");
        return;
    }
    printTableHeader();
    while (curr != NULL) {
        printProduct(curr->data);
        curr = curr->next;
    }
    printTableFooter();
}

void handleSearchByID(int saveRecent) {
    int id;
    printf("Enter Product ID to search: ");
    if (scanf("%d", &id) != 1) {
        clearInputBuffer();
        printf("Invalid ID.\n");
        return;
    }
    DLLNode *res = searchByID(idRoot, id);
    printTableHeader();
    if (res != NULL) {
        printProduct(res->data);
        if (saveRecent) recordRecentlyViewed(res->data.id);
    }
    else printf("| Product ID %-5d not found.                             |\n", id);
    printTableFooter();
}

void handleSearchByName(int saveRecent) {
    char name[50];
    clearInputBuffer();
    printf("Enter Product Name (or keyword): ");
    if (readLine(name, sizeof(name)))
        printf("[Note] Keyword too long; shortened to 49 characters.\n");
    if (strlen(name) == 0) {
        printf("Search keyword cannot be empty.\n");
        return;
    }
    searchByName(name, saveRecent);
}

void handlePriceRange() {
    float minP, maxP;
    int count = 0;
    printf("Enter Minimum Price (Rs.): ");
    if (scanf("%f", &minP) != 1 || minP < 0) {
        clearInputBuffer();
        printf("Invalid price.\n");
        return;
    }
    printf("Enter Maximum Price (Rs.): ");
    if (scanf("%f", &maxP) != 1 || maxP < 0) {
        clearInputBuffer();
        printf("Invalid price.\n");
        return;
    }
    if (minP > maxP) {
        float temp = minP;
        minP = maxP;
        maxP = temp;
    }
    printTableHeader();
    displayInPriceRange(priceRoot, minP, maxP, &count);
    if (count == 0) printf("| No products in this price range.                        |\n");
    printTableFooter();
}

void freeAllMemory() {
    while (idRoot != NULL) {
        idRoot = deleteIDBST(idRoot, idRoot->prodNode->data.id);
    }
    while (priceRoot != NULL) {
        priceRoot = deletePriceBST(priceRoot, priceRoot->prodNode);
    }
    DLLNode *curr = head;
    while (curr != NULL) {
        DLLNode *next = curr->next;
        free(curr);
        curr = next;
    }
    head = tail = NULL;
}

// ==========================================
// PORTAL MENUS (ADMIN & USER)
// ==========================================

void adminPortal() {
    int choice, id;
    float newPrice;

    while (1) {
        printf("\n============================================\n");
        printf("         ADMIN PORTAL - E-COMMERCE\n");
        printf("============================================\n");
        printf("1. Display All Products\n");
        printf("2. Add New Product\n");
        printf("3. Update Stock (Add / Remove)\n");
        printf("4. Remove Product by ID\n");
        printf("5. Change Product Price by ID\n");
        printf("6. Search Product by ID\n");
        printf("7. Search Product by Name\n");
        printf("0. Logout\n");
        printf("Enter choice: ");

        if (scanf("%d", &choice) != 1) {
            clearInputBuffer();
            printf("Invalid input. Please enter a number.\n");
            continue;
        }

        switch (choice) {
            case 1:
                displayAllProducts();
                break;

            case 2:
                handleAddProduct();
                break;

            case 3:
                handleUpdateStock();
                break;

            case 4:
                printf("Enter Product ID to remove: ");
                if (scanf("%d", &id) != 1) {
                    clearInputBuffer();
                    printf("Invalid ID.\n");
                    break;
                }
                removeProduct(id);
                break;

            case 5:
                printf("Enter Product ID: ");
                if (scanf("%d", &id) != 1) {
                    clearInputBuffer();
                    printf("Invalid ID.\n");
                    break;
                }
                printf("Enter New Price (Rs.): ");
                if (scanf("%f", &newPrice) != 1 || newPrice < 0) {
                    clearInputBuffer();
                    printf("Invalid price.\n");
                    break;
                }
                changePrice(id, newPrice);
                break;

            case 6:
                handleSearchByID(0);   // admin searches are not saved
                break;

            case 7:
                handleSearchByName(0);
                break;

            case 0:
                printf("\n[Logout] Logging out from Admin Portal...\n");
                return;

            default:
                printf("Invalid choice. Try again.\n");
        }
    }
}

void userPortal() {
    int choice;

    while (1) {
        printf("\n============================================\n");
        printf("      USER PORTAL - E-COMMERCE CATALOG\n");
        printf("============================================\n");
        printf("1. Display All Products\n");
        printf("2. Search Product by ID\n");
        printf("3. Search Product by Name\n");
        printf("4. Sort Products by Price\n");
        printf("5. Display Products Within Price Range\n");
        printf("6. Recently Searched/Viewed Products\n");
        printf("0. Back to Main Menu\n");
        printf("Enter choice: ");

        if (scanf("%d", &choice) != 1) {
            clearInputBuffer();
            printf("Invalid input. Please enter a number.\n");
            continue;
        }

        switch (choice) {
            case 1:
                displayAllProducts();
                break;

            case 2:
                handleSearchByID(1);   // saved in recent views
                break;

            case 3:
                handleSearchByName(1);
                break;

            case 4:
                sortByPriceMenu();
                break;

            case 5:
                handlePriceRange();
                break;

            case 6:
                displayRecentlyViewed();
                break;

            case 0:
                printf("\nReturning to Main Menu...\n");
                return;

            default:
                printf("Invalid choice. Try again.\n");
        }
    }
}

// ==========================================
// MAIN LOGIN CONTROLLER
// ==========================================

int main() {
    // Load saved catalog or seed default catalog on first run
    loadCatalogFromFile();

    int portalChoice;
    char username[30], password[30];

    while (1) {
        printf("\n============================================\n");
        printf("          E-COMMERCE LOGIN PORTAL\n");
        printf("============================================\n");
        printf("1. Admin Login\n");
        printf("2. User Portal\n");
        printf("0. Exit Application\n");
        printf("Select Option: ");

        if (scanf("%d", &portalChoice) != 1) {
            clearInputBuffer();
            printf("Invalid input. Please enter a number.\n");
            continue;
        }

        if (portalChoice == 0) {
            saveCatalogToFile();
            freeAllMemory();
            printf("Exiting application...\n");
            break;
        } else if (portalChoice == 1) {
            clearInputBuffer();
            printf("Enter Admin Username: ");
            readLine(username, sizeof(username));

            printf("Enter Admin Password: ");
            readLine(password, sizeof(password));

            if (strcmp(username, "admin") == 0 && strcmp(password, "admin123") == 0) {
                printf("\n[Access Granted] Welcome, Admin!\n");
                showLowStockWarning(0);   // automatic alert on login
                adminPortal();
            } else {
                printf("\n[Access Denied] Invalid Admin username or password!\n");
            }
        } else if (portalChoice == 2) {
            userPortal();
        } else {
            printf("Invalid choice. Try again.\n");
        }
    }

    return 0;
}
