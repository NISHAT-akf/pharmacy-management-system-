/* PHARMACY MANAGEMENT SYSTEM (console program in C): medicines, stock, suppliers,
   customers, sales and billing. Data is saved in files and loaded at start-up. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>

/* ---------- settings (change them here) ---------- */
#define MAX_MEDS     500
#define MAX_SUPS     100
#define MAX_CUSTS    500
#define MAX_SALES    3000
#define MAX_STOCK    1000
#define LOW_STOCK    10       /* 10 units or fewer = low stock          */
#define NEAR_DAYS    30       /* expires within 30 days = near expiry   */
#define TAX_RATE     0.05f    /* example 5 percent, set your own rate   */

/* ---------- structures: one "form" for each kind of record ---------- */
typedef struct { int day, month, year; } Date;

typedef struct {
    int   id;
    char  name[50], category[30], manufacturer[50], batch[20];
    float price;
    int   qty;
    Date  expiry;
} Medicine;

typedef struct { int id; char name[50], phone[20], supplies[50]; } Supplier;
typedef struct { char name[50], phone[20]; } Customer;

typedef struct {                       /* one line of a bill */
    int   billNo, medId, qty;
    char  medName[50], phone[20];      /* phone links the line to a customer */
    float price, total;
    Date  date;
} Sale;

typedef struct { int medId, supId, qty; Date date; } StockRecord;

/* ---------- arrays (the filing trays) and their counters ---------- */
Medicine    meds[MAX_MEDS];       int medCount   = 0;
Supplier    sups[MAX_SUPS];       int supCount   = 0;
Customer    custs[MAX_CUSTS];     int custCount  = 0;
Sale        sales[MAX_SALES];     int saleCount  = 0;
StockRecord stock[MAX_STOCK];     int stockCount = 0;

/* ================= safe input ================= */
void readText(const char *prompt, char *dest, int size) {
    printf("%s", prompt);
    if (fgets(dest, size, stdin) == NULL) exit(0);   /* input closed */
    dest[strcspn(dest, "\n")] = '\0';                /* remove Enter key */
}

/* one helper reads any kind of number: fmt is "%d" for int or "%f" for float */
void readNumber(const char *prompt, const char *fmt, void *out) {
    char line[100];
    while (1) {
        readText(prompt, line, sizeof(line));
        if (sscanf(line, fmt, out) == 1) return;
        printf("  Please type a valid number.\n");
    }
}
int   readInt(const char *prompt)   { int v;   readNumber(prompt, "%d", &v); return v; }
float readFloat(const char *prompt) { float v; readNumber(prompt, "%f", &v); return v; }
int askYes(const char *prompt) {
    char a[10];
    readText(prompt, a, sizeof(a));
    return a[0] == 'y' || a[0] == 'Y';
}

/* ================= dates ================= */
Date getToday(void) {
    time_t t = time(NULL);
    struct tm *n = localtime(&t);
    Date d = { n->tm_mday, n->tm_mon + 1, n->tm_year + 1900 };
    return d;
}

/* 15 March 2027 -> 20270315, so dates compare with < and > */
int dateNum(Date d) { return d.year * 10000 + d.month * 100 + d.day; }

int daysBetween(Date a, Date b) {
    struct tm x = {0}, y = {0};
    x.tm_mday = a.day; x.tm_mon = a.month - 1; x.tm_year = a.year - 1900;
    y.tm_mday = b.day; y.tm_mon = b.month - 1; y.tm_year = b.year - 1900;
    x.tm_hour = y.tm_hour = 12;  x.tm_isdst = y.tm_isdst = -1;
    return (int)(difftime(mktime(&y), mktime(&x)) / 86400.0 + 0.5);
}
int validDate(Date d) {
    int dm[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (d.year % 4 == 0 && (d.year % 100 != 0 || d.year % 400 == 0)) dm[1] = 29;
    return d.year >= 2000 && d.year <= 2100 && d.month >= 1 && d.month <= 12
           && d.day >= 1 && d.day <= dm[d.month - 1];
}
Date readDate(const char *label) {
    Date d;
    do {
        printf("%s\n", label);
        d.day   = readInt("  Day   : ");
        d.month = readInt("  Month : ");
        d.year  = readInt("  Year  : ");
        if (!validDate(d)) printf("  That is not a real date. Try again.\n");
    } while (!validDate(d));
    return d;
}

/* ================= files (FR-17) ================= */
void saveFile(const char *file, void *data, size_t size, int count) {
    FILE *fp = fopen(file, "wb");
    if (fp == NULL) { printf("Warning: could not save %s\n", file); return; }
    fwrite(data, size, count, fp);  fclose(fp);
}
int loadFile(const char *file, void *data, size_t size, int max) {
    FILE *fp = fopen(file, "rb");
    if (fp == NULL) return 0;                        /* first run: no file yet */
    int n = (int)fread(data, size, max, fp);
    fclose(fp);  return n;
}

void saveAll(void) {
    saveFile("medicines.dat",  meds,  sizeof(Medicine),    medCount);
    saveFile("suppliers.dat",  sups,  sizeof(Supplier),    supCount);
    saveFile("customers.dat",  custs, sizeof(Customer),    custCount);
    saveFile("sales.dat",      sales, sizeof(Sale),        saleCount);
    saveFile("stock.dat",      stock, sizeof(StockRecord), stockCount);
}
void loadAll(void) {
    medCount   = loadFile("medicines.dat", meds,  sizeof(Medicine),    MAX_MEDS);
    supCount   = loadFile("suppliers.dat", sups,  sizeof(Supplier),    MAX_SUPS);
    custCount  = loadFile("customers.dat", custs, sizeof(Customer),    MAX_CUSTS);
    saleCount  = loadFile("sales.dat",     sales, sizeof(Sale),        MAX_SALES);
    stockCount = loadFile("stock.dat",     stock, sizeof(StockRecord), MAX_STOCK);
}

/* ================= helpers: find, print, expiry ================= */
int findMed(int id) {                 /* position in array, or -1 */
    for (int i = 0; i < medCount; i++) if (meds[i].id == id) return i;
    return -1;
}
int findSup(int id) {
    for (int i = 0; i < supCount; i++) if (sups[i].id == id) return i;
    return -1;
}
int findCust(const char *phone) {
    for (int i = 0; i < custCount; i++) if (strcmp(custs[i].phone, phone) == 0) return i;
    return -1;
}
void lower(char *s) {
    for (; *s; s++) *s = (char)tolower((unsigned char)*s);
}

void printHeader(void) {
    printf("%-5s %-20s %-12s %9s %5s %-10s %-10s\n",
           "ID", "Name", "Category", "Price", "Qty", "Batch", "Expiry");
    printf("-------------------------------------------------------------------\n");
}
void printMed(const Medicine *m) {
    printf("%-5d %-20s %-12s %9.2f %5d %-10s %02d/%02d/%04d\n", m->id, m->name,
           m->category, m->price, m->qty, m->batch,
           m->expiry.day, m->expiry.month, m->expiry.year);
}
int isExpired(const Medicine *m) {
    return dateNum(m->expiry) < dateNum(getToday());
}
int isNearExpiry(const Medicine *m) {
    return !isExpired(m) && daysBetween(getToday(), m->expiry) <= NEAR_DAYS;
}

/* ================= A. medicine management ================= */

void addMedicine(void) {  /* FR-01, FR-02: add medicine, no duplicate ID */
    if (medCount >= MAX_MEDS) { printf("The medicine list is full.\n"); return; }
    Medicine m;
    m.id = readInt("Medicine ID: ");
    if (m.id <= 0) { printf("The ID must be a positive number.\n"); return; }
    if (findMed(m.id) != -1) {
        printf("Error: ID %d is already used by another medicine.\n", m.id);
        return;
    }
    readText("Name: ", m.name, sizeof(m.name));
    if (m.name[0] == '\0') { printf("The name cannot be empty.\n"); return; }
    readText("Category: ",     m.category,     sizeof(m.category));
    readText("Manufacturer: ", m.manufacturer, sizeof(m.manufacturer));
    readText("Batch number: ", m.batch,        sizeof(m.batch));
    m.price = readFloat("Unit price: ");
    m.qty   = readInt("Starting quantity: ");
    if (m.price <= 0 || m.qty < 0) {
        printf("Price must be above 0 and quantity cannot be negative.\n");
        return;
    }
    m.expiry = readDate("Expiry date");
    if (isExpired(&m)) { printf("Already expired, so it was not added.\n"); return; }
    meds[medCount++] = m;
    saveAll();
    printf("Medicine added successfully.\n");
}

void updateMedicine(void) {  /* FR-03: update details and price */
    int pos = findMed(readInt("ID of the medicine to update: "));
    if (pos == -1) { printf("No medicine with that ID.\n"); return; }
    Medicine *m = &meds[pos];                /* m points at the real record */
    printHeader();
    printMed(m);
    printf("Change: 1.Name 2.Category 3.Manufacturer 4.Price 5.Batch 6.Expiry\n");
    switch (readInt("Choice: ")) {
        case 1: readText("New name: ", m->name, sizeof(m->name)); break;
        case 2: readText("New category: ", m->category, sizeof(m->category)); break;
        case 3: readText("New manufacturer: ", m->manufacturer, 50); break;
        case 4: {
            float p = readFloat("New unit price: ");
            if (p <= 0) { printf("Price must be above 0.\n"); return; }
            m->price = p; break;
        }
        case 5: readText("New batch: ", m->batch, sizeof(m->batch)); break;
        case 6: m->expiry = readDate("New expiry date"); break;
        default: printf("Invalid choice. Nothing changed.\n"); return;
    }
    saveAll();
    printf("Medicine updated.\n");
}

void searchMedicine(void) {  /* FR-04: search by ID or name */
    int choice = readInt("Search by 1.ID or 2.Name: "), found = 0;
    char key[50], copy[50];
    if (choice == 1) {
        int pos = findMed(readInt("Medicine ID: "));
        if (pos == -1) { printf("Not found.\n"); return; }
        printHeader();
        printMed(&meds[pos]);
    } else if (choice == 2) {
        readText("Part of the name: ", key, sizeof(key));
        lower(key);
        printHeader();
        for (int i = 0; i < medCount; i++) {
            strcpy(copy, meds[i].name);
            lower(copy);                       /* search ignores capital letters */
            if (strstr(copy, key) != NULL) { printMed(&meds[i]); found++; }
        }
        if (!found) printf("No medicine matches.\n");
    } else printf("Invalid choice.\n");
}

void removeMedicine(void) {  /* FR-05: remove a medicine */
    int pos = findMed(readInt("ID of the medicine to remove: "));
    if (pos == -1) { printf("No medicine with that ID.\n"); return; }
    printf("Removing: %s\n", meds[pos].name);
    if (!askYes("Are you sure? (y/n): ")) { printf("Cancelled.\n"); return; }
    for (int i = pos; i < medCount - 1; i++) meds[i] = meds[i + 1];  /* close the gap */
    medCount--;
    saveAll();
    printf("Medicine removed.\n");
}

/* ================= B. inventory and expiry ================= */

void listMedicines(int mode, const char *title) {  /* mode: 1 available, 2 low, 3 expired, 4 near */
    int shown = 0;
    printf("\n--- %s ---\n", title);
    printHeader();
    for (int i = 0; i < medCount; i++) {
        Medicine *m = &meds[i];
        int ok = (mode == 1) ? (m->qty > 0 && !isExpired(m))
               : (mode == 2) ? (m->qty <= LOW_STOCK)
               : (mode == 3) ? isExpired(m)
               :               isNearExpiry(m);
        if (ok) { printMed(m); shown++; }
    }
    if (!shown) printf("None.\n");
}
void expiryReport(void) {                         /* FR-08 */
    listMedicines(3, "EXPIRED medicines (must not be sold)");
    listMedicines(4, "NEAR EXPIRY (within 30 days)");
}

/* ================= C. suppliers and stock ================= */

void addSupplier(void) {  /* FR-09: add supplier */
    if (supCount >= MAX_SUPS) { printf("The supplier list is full.\n"); return; }
    Supplier s;
    s.id = readInt("Supplier ID: ");
    if (s.id <= 0 || findSup(s.id) != -1) { printf("Invalid or duplicate ID.\n"); return; }
    readText("Supplier name: ", s.name, sizeof(s.name));
    readText("Phone: ", s.phone, sizeof(s.phone));
    readText("What do they supply? ", s.supplies, sizeof(s.supplies));
    sups[supCount++] = s;
    saveAll();
    printf("Supplier added.\n");
}
void viewSuppliers(void) {
    printf("\n%-5s %-25s %-15s %-25s\n", "ID", "Name", "Phone", "Supplies");
    for (int i = 0; i < supCount; i++)
        printf("%-5d %-25s %-15s %-25s\n", sups[i].id, sups[i].name,
               sups[i].phone, sups[i].supplies);
    if (!supCount) printf("No suppliers yet.\n");
}

void restockMedicine(void) {  /* FR-10: delivery increases stock */
    if (supCount == 0) { printf("Add a supplier first (option 8).\n"); return; }
    if (stockCount >= MAX_STOCK) { printf("Stock record list is full.\n"); return; }
    int mPos = findMed(readInt("Medicine ID: "));
    if (mPos == -1) { printf("No medicine with that ID.\n"); return; }
    int supId = readInt("Supplier ID: ");
    if (findSup(supId) == -1) { printf("No supplier with that ID.\n"); return; }
    int qty = readInt("Quantity received: ");
    if (qty <= 0) { printf("Quantity must be above 0.\n"); return; }
    meds[mPos].qty += qty;                              /* stock goes up */
    StockRecord r = { meds[mPos].id, supId, qty, getToday() };
    stock[stockCount++] = r;
    saveAll();
    printf("Stock updated. %s now has %d units.\n", meds[mPos].name, meds[mPos].qty);
}

void viewStockRecords(void) {
    printf("\n%-12s %-20s %-20s %5s\n", "Date", "Medicine", "Supplier", "Qty");
    for (int i = 0; i < stockCount; i++) {
        int m = findMed(stock[i].medId), u = findSup(stock[i].supId);
        printf("%02d/%02d/%04d   %-20s %-20s %5d\n", stock[i].date.day, stock[i].date.month,
               stock[i].date.year, m != -1 ? meds[m].name : "(removed)",
               u != -1 ? sups[u].name : "(removed)", stock[i].qty);
    }
    if (!stockCount) printf("No deliveries recorded yet.\n");
}

/* ================= D. customers, sales and billing ================= */

int getCustomer(void) {  /* FR-15: find customer by phone or register */
    char phone[20];
    readText("Customer phone number: ", phone, sizeof(phone));
    if (phone[0] == '\0') { printf("A phone number is required.\n"); return -1; }
    int pos = findCust(phone);
    if (pos != -1) { printf("Welcome back, %s!\n", custs[pos].name); return pos; }
    if (custCount >= MAX_CUSTS) { printf("Customer list is full.\n"); return -1; }
    strcpy(custs[custCount].phone, phone);
    readText("New customer's name: ", custs[custCount].name, sizeof(custs[0].name));
    return custCount++;
}

void printSaleHeader(const char *title) {
    printf("\n--- %s ---\n%-6s %-12s %-18s %4s %10s\n", title,
           "Bill", "Date", "Medicine", "Qty", "Total");
    printf("--------------------------------------------------------\n");
}
void printSaleLine(const Sale *s) {
    printf("%-6d %02d/%02d/%04d   %-18s %4d %10.2f\n", s->billNo, s->date.day,
           s->date.month, s->date.year, s->medName, s->qty, s->total);
}
int nextBillNo(void) { return saleCount == 0 ? 1 : sales[saleCount - 1].billNo + 1; }
void printBill(int billNo) {  /* FR-12: subtotal, tax and final bill */
    float subtotal = 0;
    int first = -1;
    for (int i = 0; i < saleCount; i++)
        if (sales[i].billNo == billNo) { first = i; break; }
    if (first == -1) { printf("Bill not found.\n"); return; }
    int c = findCust(sales[first].phone);
    printf("\n==============================================\n");
    printf("               PHARMACY BILL\n==============================================\n");
    printf("Bill No  : %d\nDate     : %02d/%02d/%04d\nCustomer : %s\n", billNo,
           sales[first].date.day, sales[first].date.month, sales[first].date.year,
           c != -1 ? custs[c].name : "(unknown)");
    printf("----------------------------------------------\n");
    printf("%-18s %4s %9s %10s\n", "Medicine", "Qty", "Price", "Total");
    printf("----------------------------------------------\n");
    for (int i = 0; i < saleCount; i++) {
        if (sales[i].billNo != billNo) continue;
        printf("%-18s %4d %9.2f %10.2f\n", sales[i].medName, sales[i].qty,
               sales[i].price, sales[i].total);
        subtotal += sales[i].total;
    }
    printf("----------------------------------------------\n");
    printf("%-33s %10.2f\n%-33s %10.2f\n%-33s %10.2f\n", "Subtotal:", subtotal,
           "Tax:", subtotal * TAX_RATE, "FINAL BILL:", subtotal * (1 + TAX_RATE));
    printf("==============================================\n");
}

void processSale(void) {  /* FR-11, 13, 14: sale with safety checks */
    if (medCount == 0) { printf("No medicines in the system yet.\n"); return; }
    int c = getCustomer();
    if (c == -1) return;
    int billNo = nextBillNo(), items = 0;
    do {                                    /* "continue" jumps to "Add another?" */
        int pos = findMed(readInt("\nMedicine ID: ")), qty;
        if (pos == -1) { printf("  Medicine not found.\n"); continue; }
        if (isExpired(&meds[pos])) {
            printf("  %s has expired and cannot be sold.\n", meds[pos].name);
            continue;
        }
        if (meds[pos].qty == 0) { printf("  %s is out of stock.\n", meds[pos].name); continue; }
        printf("  %s, price %.2f, in stock: %d\n", meds[pos].name, meds[pos].price, meds[pos].qty);
        qty = readInt("  Quantity: ");
        if (qty <= 0) { printf("  Invalid quantity. It must be at least 1.\n"); continue; }
        if (qty > meds[pos].qty) {
            printf("  Not enough stock. Only %d left.\n", meds[pos].qty);
            continue;
        }
        if (saleCount >= MAX_SALES) { printf("  The sales list is full.\n"); continue; }

        Sale s = { billNo, meds[pos].id, qty, "", "", 0, 0, {0, 0, 0} };
        s.price = meds[pos].price;
        s.total = qty * s.price;                       /* calculated, never typed */
        s.date  = getToday();
        strcpy(s.medName, meds[pos].name);
        strcpy(s.phone, custs[c].phone);
        sales[saleCount++] = s;
        meds[pos].qty -= qty;                          /* stock goes down */
        items++;
        printf("  Added to the bill.\n");
    } while (askYes("Add another medicine? (y/n): "));

    if (items == 0) { printf("No items sold, so no bill was created.\n"); return; }
    saveAll();
    printBill(billNo);
}
void customerHistory(void) {
    char phone[20];
    readText("Customer phone number: ", phone, sizeof(phone));
    int c = findCust(phone), lines = 0;
    float spent = 0;
    if (c == -1) { printf("No customer with that phone number.\n"); return; }
    printSaleHeader(custs[c].name);
    for (int i = 0; i < saleCount; i++) {
        if (strcmp(sales[i].phone, phone) != 0) continue;
        printSaleLine(&sales[i]);
        spent += sales[i].total;
        lines++;
    }
    if (lines) printf("Total spent (before tax): %.2f\n", spent);
    else       printf("This customer has not bought anything yet.\n");
}

/* ================= E. sales reports (FR-16) ================= */

void salesReport(int onlyToday) {  /* 1 = today only, 0 = all */
    Date  now = getToday();
    float total = 0;
    int   lines = 0;
    printSaleHeader(onlyToday ? "Today's sales" : "Sales history");
    for (int i = 0; i < saleCount; i++) {
        if (onlyToday && dateNum(sales[i].date) != dateNum(now)) continue;
        printSaleLine(&sales[i]);
        total += sales[i].total;
        lines++;
    }
    if (lines) printf("Total (before tax): %.2f\n", total);
    else       printf("No sales to show.\n");
}
void totalRevenue(void) {
    float revenue = 0;
    for (int i = 0; i < saleCount; i++) revenue += sales[i].total;
    printf("\nTotal revenue (before tax): %.2f\n", revenue);
    if (saleCount) printf("Bills issued so far       : %d\n", sales[saleCount - 1].billNo);
}

/* ================= menu (FR-18) ================= */
void showMenu(void) {
    printf("\n========== PHARMACY MANAGEMENT SYSTEM ==========\n");
    printf("  1. Add medicine           9. View suppliers\n");
    printf("  2. Update medicine       10. Restock medicine\n");
    printf("  3. Search medicine       11. Stock records\n");
    printf("  4. Remove medicine       12. New sale (bill)\n");
    printf("  5. Available medicines   13. Customer history\n");
    printf("  6. Low-stock medicines   14. Today's sales\n");
    printf("  7. Expired / near-expiry 15. Sales history\n");
    printf("  8. Add supplier          16. Total revenue\n");
    printf("  0. Save and exit\n");
    printf("================================================\n");
}

int main(void) {
    int choice;
    loadAll();
    printf("Loaded %d medicines, %d customers.\n", medCount, custCount);
    do {
        showMenu();
        choice = readInt("Your choice: ");
        switch (choice) {
            case 1:  addMedicine();                                   break;
            case 2:  updateMedicine();                                break;
            case 3:  searchMedicine();                                break;
            case 4:  removeMedicine();                                break;
            case 5:  listMedicines(1, "Medicines available for sale"); break;
            case 6:  listMedicines(2, "Low stock (10 units or fewer)"); break;
            case 7:  expiryReport();                                  break;
            case 8:  addSupplier();                                   break;
            case 9:  viewSuppliers();                                 break;
            case 10: restockMedicine();                               break;
            case 11: viewStockRecords();                              break;
            case 12: processSale();                                   break;
            case 13: customerHistory();                               break;
            case 14: salesReport(1);                                  break;
            case 15: salesReport(0);                                  break;
            case 16: totalRevenue();                                  break;
            case 0:  saveAll(); printf("All data saved. Goodbye!\n"); break;
            default: printf("That option does not exist. Try again.\n");
        }
    } while (choice != 0);
    return 0;
}
