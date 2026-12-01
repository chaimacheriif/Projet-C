#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

/*
   1. STRUCTURES DE DONNÉES */

// description de l'apport de déchets
typedef struct
{
    int id;
    char type[20];
    float weight_kg;
    char date[11];
    int client_id;
} Deposit;
// informations relatives au client
typedef struct
{
    int id;
    char name[50];
    float points;
    int nb_trash; // Ajouté pour suivre le nombre de dépôts du client
    Deposit Trash[100];
} Client;

// File (FIFO) : Lots en attente de traitement
typedef struct waste_element
{
    Deposit e;
    struct waste_element *next;
} waste_element;

typedef struct
{
    waste_element *first;
    waste_element *last;
    unsigned nb_values;
} waste;

// Pile (LIFO) : Bac de stockage par type de déchet
typedef struct bin_element
{
    int id;
    char type[50];
    float weight_kg;
    struct bin_element *next;
} bin_element;
// n bin est un bac de stockage pour un type de déchet
typedef struct
{
    char name[50]; // Déplacé ici pour identifier le bac ("Plastic", "Glass"...)
    bin_element *first;
    float current_kg;
    unsigned nb_values;
    float capacity_kg;
} bin;

// Arbre Binaire : Barème des points par type de déchet
typedef struct item
{
    char name[50];
    int points;
} item;

typedef struct TreeNode
{
    struct TreeNode *right;
    struct TreeNode *left;
    item val;
} TreeNode;

// Arbre Binaire : Réseau des stations de collecte (Module Gateways)
typedef struct station
{
    int id;
    int hasGateway;
    int covered;
    struct station *left;
    struct station *right;
} station;

/* 2. GESTION DE LA FILE DE DÉCHETS (FIFO) */
// créer une file vide
void init_waste(waste *w)
{
    w->first = NULL;
    w->last = NULL;
    w->nb_values = 0;
}
// verifier si la file est vide
bool is_emptywaste(waste *w)
{
    return w->nb_values == 0;
}
// ajouter un dépôt à la fin
void enqueue(waste *w, Deposit d)
{
    waste_element *k = malloc(sizeof(waste_element));
    if (!k)
        return;
    k->e = d;
    k->next = NULL;
    if (!w->first)
        w->first = k;
    else
        w->last->next = k;
    w->last = k;
    w->nb_values++;
}
// retirer et renvoyer le premier dépôt
Deposit dequeue(waste *w)
{
    Deposit empty = {0};
    if (is_emptywaste(w))
        return empty; // Si la file est vide, elle renvoie un dépôt vide au lieu de planter

    waste_element *x = w->first;
    Deposit d = x->e;
    w->first = w->first->next;
    free(x);
    w->nb_values--;
    if (!w->first)
        w->last = NULL;
    return d;
}

/* 3. GESTION DES BACS / PILES (LIFO)*/
// initialiser un bac vide
void init_bin(bin *b, const char *name, float capacity)
{
    strcpy(b->name, name);
    b->first = NULL;
    b->current_kg = 0.0f;
    b->nb_values = 0;
    b->capacity_kg = capacity;
}

// Empile un déchet dans le bac correspondant (Push)
void push_bin(bin *b, Deposit d, const char *exact_type)
{
    if (b->current_kg + d.weight_kg > b->capacity_kg)
    {
        printf("[ALERTE] Le bac %s est plein (%.2f / %.2f kg) !\n",
               b->name, b->current_kg, b->capacity_kg);
        return;
    }
    bin_element *elem = malloc(sizeof(bin_element));
    if (!elem)
        return;

    elem->id = d.id;
    strcpy(elem->type, exact_type);
    elem->weight_kg = d.weight_kg;
    elem->next = b->first;

    b->first = elem;
    b->current_kg += d.weight_kg;
    b->nb_values++;
}

/* 4. ARBRE DES POINTS & TRI PAR ARBRE DE DÉCISION */
// créer un nœud de l'arbre des points
TreeNode *new_tree_node(const char *name, int points)
{
    TreeNode *node = malloc(sizeof(TreeNode));
    strcpy(node->val.name, name);
    node->val.points = points;
    node->left = NULL;
    node->right = NULL;
    return node;
}
// chercher un type dans l'arbre et renvoyer ses points (0 s'il n'existe pas)
int search(const char *k, TreeNode *root)
{
    if (root == NULL)
        return 0;
    if (strcmp(root->val.name, k) == 0)
        return root->val.points;
    int r = search(k, root->left);
    if (r)
        return r;
    return search(k, root->right);
}
// poser une question oui/non à l'utilisateur
int ask(const char *q, const char *trash)
{
    char c;
    printf("%s -> %s (y/n): ", trash, q);
    scanf(" %c", &c);
    return (c == 'y' || c == 'Y');
}
// enchaîner les questions
const char *distribute_types(const char *trash)
{
    if (ask("Hazardous?", trash))
    {
        if (ask("Medical/infectious?", trash))
            return "Biomedical";
        if (ask("Radioactive?", trash))
            return "Radioactive";
        return "Chemical";
    }
    if (ask("Electronic?", trash))
        return "E-waste";
    if (ask("Organic?", trash))
    {
        if (ask("Food?", trash))
            return "Food";
        return "Garden";
    }
    if (ask("Recyclable?", trash))
    {
        if (ask("Paper?", trash))
            return "Paper";
        if (ask("Plastic?", trash))
            return "Plastic";
        if (ask("Glass?", trash))
            return "Glass";
        return "Metal";
    }
    if (ask("Bulky/construction?", trash))
        return "Construction";
    if (ask("Textile?", trash))
        return "Textile";
    return "General";
}

// Oriente le déchet vers le bon bac selon son type
void route_to_bin(Deposit d, const char *type, bin *P, bin *G, bin *Pa, bin *M, bin *Other)
{
    if (strcmp(type, "Plastic") == 0)
        push_bin(P, d, type);
    else if (strcmp(type, "Glass") == 0)
        push_bin(G, d, type);
    else if (strcmp(type, "Paper") == 0)
        push_bin(Pa, d, type);
    else if (strcmp(type, "Metal") == 0)
        push_bin(M, d, type);
    else
        push_bin(Other, d, type);
}
// pour chaque dépôt du client, on demande le type, le met à jour, range le déchet dans le bon bac, puis ajoute les points au client
void analyze_trash(Client *C, TreeNode *root, bin *P, bin *G, bin *Pa, bin *M, bin *Other)
{
    for (int i = 0; i < C->nb_trash; i++)
    {
        const char *k = distribute_types(C->Trash[i].type);
        strcpy(C->Trash[i].type, k); // Met à jour le type précis du dépôt
        route_to_bin(C->Trash[i], k, P, G, Pa, M, Other);
        C->points += search(k, root);
    }
}

/* 5. RÉSEAU DE STATIONS & GATEWAYS (MODULE COMPLÉMENTAIRE)*/
// créer une station
station *new_station(int id, station *righty, station *lefty)
{
    station *s = calloc(1, sizeof(station));
    s->id = id;
    s->right = righty;
    s->left = lefty;
    return s;
}
// parcourir l'arbre en partant du bas et placer une passerelle seulement quand une station ne serait pas couverte autrement
int place(station *s, int *c)
{
    if (!s)
        return 1;
    int l = place(s->left, c);
    int r = place(s->right, c);
    if (!l || !r)
    {
        s->hasGateway = 1;
        (*c)++;
        return 2;
    }
    return (l == 2 || r == 2);
}
// lance place et renvoie le nombre minimal de passerelles nécessaires, en gérant le cas de la racine
int min_Gateway(station *s)
{
    int c = 0;
    int res = place(s, &c);
    if (res == 0)
    {
        s->hasGateway = 1;
        c++;
    }
    return c;
}
// dire si une station a une passerelle
int has_Gateway(station *s)
{
    return (s != NULL && s->hasGateway == 1);
}
// vérifier si une station est couverte par elle-même, son parent ou ses enfants
int is_covered(station *s, station *x)
{
    if (!s)
        return 0;
    else if (s->left == x || s->right == x)
    {
        return (has_Gateway(s) || has_Gateway(x) || has_Gateway(x->right) || has_Gateway(x->left));
    }
    int l = is_covered(s->left, x);
    int r = is_covered(s->right, x);
    return (l || r);
}
// afficher toutes les stations et leur état
void print_tree(station *s)
{
    if (!s)
        return;
    print_tree(s->left);
    printf("Station %d : gateway = %d\n", s->id, s->hasGateway);
    print_tree(s->right);
}

/* 6. GESTION DES CLIENTS EN MEMOIRE*/

#define MAX_CLIENTS 50
#define FICHIER_DEPOTS "deposits.txt"
#define FICHIER_CAPTEURS "sensors.txt"
#define FICHIER_CLIENTS "clients.dat"
#define FICHIER_RAPPORT "rapport.txt"

static Client clients[MAX_CLIENTS]; /* static : trop gros pour la pile */
static int nb_clients = 0;

int trouver_client(int id)
{
    for (int i = 0; i < nb_clients; i++)
        if (clients[i].id == id)
            return i;
    return -1;
}

/* Creer un client inconnu et renvoyer son indice (-1 si tableau plein) */
int creer_client(int id)
{
    if (nb_clients >= MAX_CLIENTS)
        return -1;
    Client *c = &clients[nb_clients];
    memset(c, 0, sizeof(Client));
    c->id = id;
    sprintf(c->name, "Client%d", id);
    return nb_clients++;
}

void afficher_clients(void)
{
    printf("\n=== CLIENTS (%d) ===\n", nb_clients);
    for (int i = 0; i < nb_clients; i++)
        printf("#%d %-12s %6.1f pts, %d depot(s)\n",
               clients[i].id, clients[i].name, clients[i].points, clients[i].nb_trash);
}

/* 7. FICHIERS*/

/* ---- 7.1 FICHIER TEXTE (lecture) : deposits.txt -> file FIFO ----
   Format d'une ligne : id type poids date client_id
   Exemple          : 1 Plastic 2.5 2026-12-01 101               */
int charger_depots(waste *w, const char *nom_fichier)
{
    FILE *f = fopen(nom_fichier, "r");
    if (!f)
    {
        printf("Erreur : impossible d'ouvrir %s\n", nom_fichier);
        return 0;
    }
    Deposit d;
    int n = 0;
    while (fscanf(f, "%d %19s %f %10s %d",
                  &d.id, d.type, &d.weight_kg, d.date, &d.client_id) == 5)
    {
        enqueue(w, d);
        n++;
    }
    fclose(f);
    return n;
}

/* ---- 7.2 FICHIER TEXTE (lecture) : sensors.txt -> niveaux des bacs ----
   Format d'une ligne : nom_du_bac kg_actuels
   Exemple          : Glass 92.0                                  */
int lire_capteurs(const char *nom_fichier, bin *bacs[], int nb_bacs)
{
    FILE *f = fopen(nom_fichier, "r");
    if (!f)
    {
        printf("Erreur : impossible d'ouvrir %s\n", nom_fichier);
        return 0;
    }
    char nom[50];
    float kg;
    int n = 0;
    while (fscanf(f, "%49s %f", nom, &kg) == 2)
    {
        for (int i = 0; i < nb_bacs; i++)
        {
            if (strcmp(bacs[i]->name, nom) == 0)
            {
                bacs[i]->current_kg = kg;
                n++;
                if (kg >= 0.9f * bacs[i]->capacity_kg)
                    printf("[ALERTE CAPTEUR] Bac %s rempli a plus de 90%% (%.1f / %.1f kg)\n",
                           nom, kg, bacs[i]->capacity_kg);
            }
        }
    }
    fclose(f);
    return n;
}

/* ---- 7.3 FICHIER BINAIRE : clients.dat ----
   Contenu : un entier (nombre de clients) puis les structures Client brutes.
   Ecriture : fwrite  /  Lecture : fread                                    */
int sauvegarder_clients_bin(const char *nom_fichier)
{
    FILE *f = fopen(nom_fichier, "wb");
    if (!f)
    {
        printf("Erreur : impossible d'ecrire %s\n", nom_fichier);
        return 0;
    }
    fwrite(&nb_clients, sizeof(int), 1, f);
    int ecrits = (int)fwrite(clients, sizeof(Client), nb_clients, f);
    fclose(f);
    return ecrits == nb_clients;
}

int charger_clients_bin(const char *nom_fichier)
{
    FILE *f = fopen(nom_fichier, "rb");
    if (!f)
        return 0; /* premier lancement : pas encore de fichier, ce n'est pas une erreur */

    int n = 0;
    if (fread(&n, sizeof(int), 1, f) != 1 || n < 0 || n > MAX_CLIENTS)
    {
        printf("Fichier %s invalide ou corrompu.\n", nom_fichier);
        fclose(f);
        return 0;
    }
    int lus = (int)fread(clients, sizeof(Client), n, f);
    fclose(f);
    nb_clients = lus;
    return lus;
}

/* ---- 7.4 FICHIER TEXTE (ecriture) : rapport.txt ---- */
int ecrire_rapport(const char *nom_fichier, bin *bacs[], int nb_bacs)
{
    FILE *f = fopen(nom_fichier, "w");
    if (!f)
    {
        printf("Erreur : impossible d'ecrire %s\n", nom_fichier);
        return 0;
    }
    float total = 0;
    fprintf(f, "===== RAPPORT DU CENTRE DE RECYCLAGE =====\n\n");
    fprintf(f, "--- Bacs ---\n");
    for (int i = 0; i < nb_bacs; i++)
    {
        float pct = 100.0f * bacs[i]->current_kg / bacs[i]->capacity_kg;
        fprintf(f, "%-14s %7.2f / %7.2f kg (%5.1f %%), %u element(s)\n",
                bacs[i]->name, bacs[i]->current_kg, bacs[i]->capacity_kg, pct, bacs[i]->nb_values);
        total += bacs[i]->current_kg;
    }
    fprintf(f, "Total stocke : %.2f kg\n\n", total);
    fprintf(f, "--- Clients ---\n");
    for (int i = 0; i < nb_clients; i++)
        fprintf(f, "#%d %-12s %6.1f pts, %d depot(s)\n",
                clients[i].id, clients[i].name, clients[i].points, clients[i].nb_trash);
    fclose(f);
    return 1;
}

/*  8. TRAITEMENT DE LA FILE (relie fichiers, file, tri et bacs) */

static const char *TYPES_CONNUS[] = {"Biomedical", "Radioactive", "Chemical", "E-waste", "Food",
                                     "Garden", "Paper", "Plastic", "Glass", "Metal",
                                     "Construction", "Textile", "General"};

int type_connu(const char *t)
{
    for (int i = 0; i < 13; i++)
        if (strcmp(t, TYPES_CONNUS[i]) == 0)
            return 1;
    return 0;
}

/* Un depot dont le type est deja un type officiel n'a pas besoin de questions ;
   sinon (ex. "Bouteille") on passe par l'arbre de decision. */
void traiter_depot(Deposit d, TreeNode *root, bin *P, bin *G, bin *Pa, bin *M, bin *Other)
{
    int idx = trouver_client(d.client_id);
    if (idx < 0)
        idx = creer_client(d.client_id);
    if (idx < 0)
    {
        printf("Tableau de clients plein, depot %d ignore.\n", d.id);
        return;
    }
    Client *c = &clients[idx];

    if (!type_connu(d.type))
    {
        const char *k = distribute_types(d.type);
        strcpy(d.type, k);
    }
    route_to_bin(d, d.type, P, G, Pa, M, Other);
    c->points += search(d.type, root);

    if (c->nb_trash < 100)
        c->Trash[c->nb_trash++] = d;
    else
        printf("Historique plein pour le client %d.\n", c->id);
}

void traiter_file(waste *w, TreeNode *root, bin *P, bin *G, bin *Pa, bin *M, bin *Other)
{
    int n = 0;
    while (!is_emptywaste(w))
    {
        traiter_depot(dequeue(w), root, P, G, Pa, M, Other);
        n++;
    }
    printf("%d depot(s) traite(s).\n", n);
}

/* 9. MAIN AVEC MENU*/

int main()
{
    bin P, G, Pa, M, Other;
    init_bin(&P, "Plastic", 100.0f);
    init_bin(&G, "Glass", 150.0f);
    init_bin(&Pa, "Paper", 80.0f);
    init_bin(&M, "Metal", 120.0f);
    init_bin(&Other, "General/Other", 200.0f);
    bin *bacs[5] = {&P, &G, &Pa, &M, &Other};

    TreeNode *points_root = new_tree_node("Plastic", 10);
    points_root->left = new_tree_node("Paper", 5);
    points_root->right = new_tree_node("Glass", 15);
    points_root->right->right = new_tree_node("Metal", 20);

    station *s3 = new_station(3, NULL, NULL);
    station *s2 = new_station(2, s3, NULL);
    station *root_station = new_station(1, s2, NULL);
    printf("Gateways minimum : %d\n", min_Gateway(root_station));

    waste file_attente;
    init_waste(&file_attente);

    int n = charger_clients_bin(FICHIER_CLIENTS);
    printf("%d client(s) recharge(s) depuis %s\n", n, FICHIER_CLIENTS);

    int choix;
    do
    {
        printf("\n===== MENU =====\n"
               "1. Charger les depots (%s)\n"
               "2. Lire les capteurs (%s)\n"
               "3. Traiter la file d'attente\n"
               "4. Afficher les clients\n"
               "5. Sauvegarder (%s + %s)\n"
               "0. Quitter\n> ",
               FICHIER_DEPOTS, FICHIER_CAPTEURS, FICHIER_CLIENTS, FICHIER_RAPPORT);
        if (scanf("%d", &choix) != 1)
            break;

        switch (choix)
        {
        case 1:
            printf("%d depot(s) ajoute(s) a la file.\n", charger_depots(&file_attente, FICHIER_DEPOTS));
            break;
        case 2:
            printf("%d bac(s) mis a jour.\n", lire_capteurs(FICHIER_CAPTEURS, bacs, 5));
            break;
        case 3:
            traiter_file(&file_attente, points_root, &P, &G, &Pa, &M, &Other);
            break;
        case 4:
            afficher_clients();
            break;
        case 5:
            if (sauvegarder_clients_bin(FICHIER_CLIENTS) && ecrire_rapport(FICHIER_RAPPORT, bacs, 5))
                printf("Sauvegarde effectuee.\n");
            break;
        }
    } while (choix != 0);

    /* sauvegarde automatique a la sortie */
    sauvegarder_clients_bin(FICHIER_CLIENTS);
    ecrire_rapport(FICHIER_RAPPORT, bacs, 5);
    return 0;
}
