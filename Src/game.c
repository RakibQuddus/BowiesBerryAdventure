#include "main.h"
#include "game.h"
#include <string.h>

extern UART_HandleTypeDef huart2;
extern int checkAnswer(int answer, int correct);
extern int countSpecials(int *berries);
extern int pieEnding(int *used);

/* One state variable controls which screen receives the next command. */
typedef enum {
    MENU, MODE, CHARACTER, INTRO, FOREST, HUB, FOX, FOX_PUZZLE,
    SIGN, SIGN_PUZZLE, SIGN_BUNDLE, POND, GIFT_PUZZLE, GIFT_CONFIRM,
    FINISH, PIE, WIN, QUIT
} State;

static State state, savedState;
static int active, hard, character, basic, repaired, gift, pieCount;
static int berries[3], used[6];
static const char *names[] = {"Corn", "Ruby", "Bint", "Orion"};
static const char *ingredients[] = {"Red currants", "Blackberries", "Blueberries",
    "Radiant Raspberries", "Delicate Dewberries", "Clementine Cloudberries"};

/* Blocking UART: one command at a time, no receive interrupt needed. */
static void sendMsg(const char *msg)
{
    HAL_UART_Transmit(&huart2, (uint8_t *)msg, (uint16_t)strlen(msg), HAL_MAX_DELAY);
}

static char getKey(void)
{
    uint8_t key;
    for (;;) {
        if (HAL_UART_Receive(&huart2, &key, 1, HAL_MAX_DELAY) != HAL_OK) continue;
        if (key == '\r' || key == '\n') continue;
        if (key >= 'A' && key <= 'Z') key += 'a' - 'A';
        char echo[4] = {(char)key, '\r', '\n', '\0'};
        sendMsg(echo);
        return (char)key;
    }
}

static void clearScreen(void) { sendMsg("\033[2J\033[H"); }

/* Map areas are connected rooms. The player position is a room marker. */
static void showMap(void)
{
    int place = 0;
    if (state == FOREST) place = 1;
    else if (state == HUB || state == FINISH || state == SIGN ||
             state == SIGN_PUZZLE || state == SIGN_BUNDLE) place = 2;
    else if (state == FOX || state == FOX_PUZZLE) place = 3;
    else if (state == POND || state == GIFT_PUZZLE || state == GIFT_CONFIRM) place = 4;
    sendMsg("\r\n========== FIDDLEWOOD MAP ==========\r\n");
    sendMsg(place == 0 ? "             [P Cottage]\r\n" : "             [  Cottage]\r\n");
    sendMsg("                   |\r\n");
    sendMsg(place == 1 ? "       [P Fiddlewood Forest]" : "       [  Fiddlewood Forest]");
    sendMsg(basic ? "\r\n" : " B\r\n");
    sendMsg("                   |\r\n");
    sendMsg(place == 2 ? "            [P Crossroads]" : "            [  Crossroads]");
    sendMsg(berries[1] ? "\r\n" : " D\r\n");
    sendMsg("           /               \\\r\n");
    sendMsg(place == 3 ? "[P Finn Stump]" : "[  Finn Stump]");
    sendMsg(berries[0] ? "   " : " R ");
    sendMsg(place == 4 ? " [P Pebble Pond]" : " [  Pebble Pond]");
    sendMsg(berries[2] ? "\r\n" : " C\r\n");
    sendMsg("P=Player B=Basic berries R=Raspberries\r\nD=Dewberries C=Cloudberries\r\n");
}

static void inventory(void)
{
    sendMsg("Basket: ");
    if (basic) sendMsg("Red currants, blackberries, blueberries; ");
    for (int i=0; i<3; i++) {
        if (berries[i]) { sendMsg(ingredients[i+3]); sendMsg("; "); }
    }
    if (!basic && countSpecials(berries)==0) sendMsg("empty");
    sendMsg("\r\n");
}

static void reward(int i)
{
    berries[i] = 1;
    sendMsg("\r\nYou received "); sendMsg(ingredients[i+3]); sendMsg("!\r\n");
    if (i==0) sendMsg("    \\|/\r\n   (o o)\r\n  (o o o)\r\n   (o o)\r\n    (_)\r\n");
    else if (i==1) sendMsg("     /\\\r\n    /  \\\r\n   (@@@@)\r\n  (@@@@@@)\r\n   (@@@@)\r\n");
    else sendMsg("     \\|/\r\n   .-o-o-.\r\n  ( o o o )\r\n   `-o-o-'\r\n");
    sendMsg("Press any key to continue.\r\n"); getKey();
    if (countSpecials(berries)==3) {
        sendMsg("Bowie: We found all three! Let's go home!\r\nPress any key.\r\n"); getKey();
        state=PIE;
    } else state=HUB;
}

static void newGame(void)
{
    basic=0; repaired=0; pieCount=0; gift=0; hard=0; character=0;
    for (int i=0; i<3; i++) berries[i]=0;
    for (int i=0; i<6; i++) used[i]=0;
    active=1; state=MODE;
}

/* Display and process one screen at a time. */
static void display(void)
{
    clearScreen();
    switch (state) {
    case MENU:
        sendMsg("=== BOWIE'S BERRY ADVENTURE ===\r\n1 Start Game\r\n2 Continue\r\n3 Credits\r\n4 Quit\r\n");
        break;
    case MODE:
        sendMsg("Choose difficulty:\r\n1 Standard (Easy)\r\n2 Challenge (Hard)\r\n");
        break;
    case CHARACTER:
        sendMsg("Choose your character:\r\n1 Corn\r\n2 Ruby\r\n3 Bint\r\n4 Orion\r\n");
        break;
    case INTRO:
        sendMsg("Bowie's Cottage\r\nWelcome, "); sendMsg(names[character]);
        sendMsg("! Grandma Bear's pie needs three special berries.\r\nLet's find them in Fiddlewood!\r\n1 Leave cottage\r\n");
        break;
    case FOREST:
        sendMsg("Fiddlewood Forest: Tall trees and berry bushes surround you.\r\n  /\\   /\\   /\\  \r\n /__\\ /__\\ /__\\ \r\n   |    |    |  \r\n"); showMap();
        sendMsg("1 Look left and gather berries\r\n2 Look right and explore\r\n3 Follow the trail to the Crossroads\r\n");
        break;
    case HUB:
        sendMsg("Crossroads: Three paths await you.\r\n"); showMap(); inventory();
        sendMsg("1 Finnegan's Way\r\n2 Inspect broken sign\r\n3 Pebble Pond\r\n4 Head home\r\n5 Back to Forest\r\n");
        break;
    case FOX:
        sendMsg("Finnegan Fox's Fantastic Riddle!\r\nPrize: Radiant Raspberries\r\n1 Try the riddle\r\n2 Return to Crossroads\r\n");
        break;
    case FOX_PUZZLE:
        if (hard) sendMsg("I have keys but no locks, space but no rooms, and you can enter but not leave.\r\n1 A map\r\n2 A door\r\n3 A keyboard\r\n");
        else sendMsg("What has hands but cannot clap?\r\nHint: It tells time.\r\n1 A clock\r\n2 A tree\r\n3 A fox\r\n");
        break;
    case SIGN:
        sendMsg("The sign at the Crossroads is broken.\r\n1 Repair the sign\r\n2 Inspect the bundle\r\n3 Return to Crossroads\r\n");
        break;
    case SIGN_PUZZLE:
        if (hard) sendMsg("Fix the sign by completing the number pattern: 2, 6, 12, 20, ?\r\n1 28\r\n2 30\r\n3 32\r\n");
        else sendMsg("The sign needs 5 nails. You found 2. How many more?\r\n1 2\r\n2 3\r\n3 4\r\n");
        break;
    case SIGN_BUNDLE:
        sendMsg("A bundle rests beneath the sign.\r\n1 Open bundle\r\n2 Return to Crossroads\r\n");
        break;
    case POND:
        sendMsg("Pebble Pond: Rustling reeds reveal Mr. and Mrs. Duck.\r\n    __     __\r\n ~ (o> ~  (o> ~\r\n ~~~~~~~~~~~~~~\r\nHelp find a nest-warming gift for Mrs. Duck!\r\n1 Inspect pebble pile\r\n2 Return to Crossroads\r\n");
        break;
    case GIFT_PUZZLE:
        if (hard) sendMsg("Mrs. Duck wants a stone that is round, smooth and not gray.\r\n1 Rough blue round stone\r\n2 Smooth gray round stone\r\n3 Smooth white round stone\r\n");
        else sendMsg("Mrs. Duck likes shiny round gifts. Choose one.\r\n1 Shiny round pebble\r\n2 Sharp rock\r\n3 Twig\r\n");
        break;
    case GIFT_CONFIRM:
        sendMsg("Give this gift to Mrs. Duck?\r\n1 Yes\r\n2 Choose another\r\n");
        break;
    case FINISH:
        sendMsg("Finish the adventure now? You may still have berries to find.\r\n1 Yes, bake the pie\r\n2 Continue exploring\r\n");
        break;
    case PIE:
        sendMsg("Bowie's Cottage: Choose three different berries for the pie.\r\n");
        sendMsg("Ingredients remaining:\r\n");
        for (int i=0; i<6; i++) {
            if (!used[i] && (i<3 ? basic : berries[i-3])) {
                char number[4]={(char)('1'+i), ' ', '\0', '\0'};
                sendMsg(number); sendMsg(ingredients[i]); sendMsg("\r\n");
            }
        }
        { char count[]="Selected: 0/3\r\n"; count[10]=(char)('0'+pieCount); sendMsg(count); }
        sendMsg("7 Return to Crossroads (reset pie selection)\r\n");
        break;
    case WIN:
        sendMsg("       ___________\r\n      / # # # # # \\\r\n     (_____________)\r\n       \\_________/\r\n\r\nYOU WIN!\r\n");
        switch (pieEnding(&used[3])) {
        case 0: sendMsg("BERRY BASIC - A delicious ordinary pie!\r\n");
        break;
        case 1: sendMsg("BERRY BAKEWELL - A wonderful special pie!\r\n");
        break;
        case 2: sendMsg("BOW-TASTIC! Grandma Bear's perfect recipe!\r\n");
        break;
        }
        sendMsg("1 Main menu\r\n");
        break;
    case QUIT: sendMsg("Goodbye! Press 1 to return to the menu.\r\n");
        break;
    }
    if (active && state!=MENU && state!=WIN && state!=QUIT)
        sendMsg("[M] Map  [P] Pause to menu\r\n");
    sendMsg("> ");
}

static void notice(const char *msg)
{
    sendMsg(msg); sendMsg("\r\nPress any key.\r\n"); getKey();
}

static void process(char key)
{
    int choice = key-'0';
    if (active && state!=MENU && state!=WIN && state!=QUIT) {
        if (key=='m') { showMap(); inventory(); notice(""); return; }
        if (key=='p') { savedState=state; state=MENU; return; }
    }
    switch (state) {
    case MENU:
        if (choice==1) newGame();
        else if (choice==2) { if (active) state=savedState; else notice("No adventure to continue."); }
        else if (choice==3) notice("Bowie's Berry Adventure | C and ARM assembly | STM32 HAL");
        else if (choice==4) { active=0; state=QUIT; }
        break;
    case MODE: if (choice==1 || choice==2) { hard=choice-1; state=CHARACTER; } break;
    case CHARACTER: if (choice>=1 && choice<=4) { character=choice-1; state=INTRO; } break;
    case INTRO: if (choice==1) state=FOREST; break;
    case FOREST:
        if (choice==1 || choice==2) { basic=1; notice("You gathered red currants, blackberries and blueberries!"); }
        else if (choice==3) state=HUB;
        break;
    case HUB:
        if (choice==1) { if (berries[0]) notice("Finnegan already gave you his berries."); else state=FOX; }
        else if (choice==2) { if (berries[1]) notice("The sign is repaired and the bundle is empty."); else state=SIGN; }
        else if (choice==3) { if (berries[2]) notice("The Ducks already gave you their berries."); else state=POND; }
        else if (choice==4) state=FINISH;
        else if (choice==5) state=FOREST;
        break;
    case FOX: if (choice==1) state=FOX_PUZZLE; else if (choice==2) state=HUB; break;
    case FOX_PUZZLE:
        if (choice>=1 && choice<=3) {
            if (checkAnswer(choice, hard ? 3 : 1)) reward(0);
            else { notice("Wrong! Finnegan sends you back. Try again later."); state=HUB; }
        } break;
    case SIGN:
        if (choice==1) { if (repaired) state=SIGN_BUNDLE; else state=SIGN_PUZZLE; }
        else if (choice==2) state=SIGN_BUNDLE;
        else if (choice==3) state=HUB;
        break;
    case SIGN_PUZZLE:
        if (choice>=1 && choice<=3) {
            if (checkAnswer(choice,2)) { repaired=1; notice("Sign repaired! A bundle has appeared."); state=SIGN_BUNDLE; }
            else { notice("Not quite. Try repairing it again."); state=SIGN; }
        } break;
    case SIGN_BUNDLE:
        if (choice==1) {
            if (repaired) { sendMsg("Note: Thanks for fixing the sign!\r\n"); reward(1); }
            else { notice("No reward yet. Repair the sign first."); state=HUB; }
        } else if (choice==2) state=HUB;
        break;
    case POND: if (choice==1) state=GIFT_PUZZLE; else if (choice==2) state=HUB; break;
    case GIFT_PUZZLE: if (choice>=1 && choice<=3) { gift=choice; state=GIFT_CONFIRM; } break;
    case GIFT_CONFIRM:
        if (choice==1) {
            if (checkAnswer(gift,hard ? 3 : 1)) reward(2);
            else { notice("That isn't quite what Mrs. Duck wants. Choose again."); state=GIFT_PUZZLE; }
        } else if (choice==2) state=GIFT_PUZZLE;
        break;
    case FINISH:
        if (choice==1) {
            if (!basic && countSpecials(berries)<3) { notice("You need three ingredients. Gather berries in the forest first."); state=FOREST; }
            else state=PIE;
        } else if (choice==2) state=HUB;
        break;
    case PIE:
        if (choice>=1 && choice<=6) {
            int i=choice-1;
            if (!used[i] && (i<3 ? basic : berries[i-3])) {
                used[i]=1; pieCount++;
                if (pieCount==3) { active=0; state=WIN; }
            } else notice("That ingredient is unavailable or already selected.");
        } else if (choice==7) {
            pieCount=0; for(int i=0;i<6;i++) used[i]=0; state=HUB;
        } break;
    case WIN: case QUIT: if (choice==1) state=MENU; break;
    }
}

void runGame(void)
{
    state=MENU; active=0;
    for (;;) { display(); process(getKey()); }
}
