#include <emscripten/bind.h>
#include <vector>
#include <string>
#include <algorithm>
#include <random>
#include <chrono>
#include <map>
#include <set>
#include <sstream>

// ─── Types ────────────────────────────────────────────────────────────────────

struct Card {
    std::string rank;
    std::string suit; // "S","H","D","C"
    int value;
};

struct HandResult {
    int rank;
    std::vector<int> tiebreak;
    std::string name;
    std::vector<Card> bestCards;
};

// ─── Deck ─────────────────────────────────────────────────────────────────────

static const std::vector<std::string> RANKS = {"2","3","4","5","6","7","8","9","10","J","Q","K","A"};
static const std::vector<std::string> SUITS  = {"S","H","D","C"};

static std::mt19937 RNG(
    (unsigned)std::chrono::steady_clock::now().time_since_epoch().count());

static std::vector<Card> makeDeck() {
    std::vector<Card> deck;
    int v = 2;
    for (auto& r : RANKS) {
        for (auto& s : SUITS)
            deck.push_back({r, s, v});
        ++v;
    }
    return deck;
}

static void shuffleDeck(std::vector<Card>& deck) {
    std::shuffle(deck.begin(), deck.end(), RNG);
}

// ─── Evaluation ───────────────────────────────────────────────────────────────

static HandResult evalFive(const std::vector<Card>& c) {
    std::vector<int> vals;
    for (auto& x : c) vals.push_back(x.value);
    std::sort(vals.rbegin(), vals.rend());

    bool isFlush = true;
    for (int i = 1; i < 5; ++i)
        if (c[i].suit != c[0].suit) { isFlush = false; break; }

    std::vector<int> sv = vals;
    std::sort(sv.begin(), sv.end());
    bool isStraight = false;
    int straightHigh = sv[4];
    if ((int)std::set<int>(sv.begin(),sv.end()).size()==5 && sv[4]-sv[0]==4)
        isStraight = true;
    if (!isStraight && sv[0]==2&&sv[1]==3&&sv[2]==4&&sv[3]==5&&sv[4]==14)
        { isStraight = true; straightHigh = 5; }

    std::map<int,int> cnt;
    for (int v : vals) cnt[v]++;
    std::vector<std::pair<int,int>> freq(cnt.begin(), cnt.end());
    std::sort(freq.begin(), freq.end(), [](auto& a, auto& b){
        return a.second != b.second ? a.second > b.second : a.first > b.first;
    });
    std::vector<int> grp, gsz;
    for (auto& p : freq) { grp.push_back(p.first); gsz.push_back(p.second); }

    if (isFlush && isStraight) {
        if (straightHigh==14 && sv[3]==13)
            return {9,{14},"Royal flush",c};
        return {8,{straightHigh},"Straight flush",c};
    }
    if (gsz[0]==4) return {7,{grp[0],grp[1]},"Four of a kind",c};
    if (gsz[0]==3&&(int)gsz.size()>1&&gsz[1]==2) return {6,{grp[0],grp[1]},"Full house",c};
    if (isFlush) return {5,vals,"Flush",c};
    if (isStraight) return {4,{straightHigh},"Straight",c};
    if (gsz[0]==3) {
        std::vector<int> tb={grp[0]};
        for (int i=1;i<(int)grp.size();i++) tb.push_back(grp[i]);
        return {3,tb,"Three of a kind",c};
    }
    if (gsz[0]==2&&(int)gsz.size()>1&&gsz[1]==2)
        return {2,{grp[0],grp[1],grp[2]},"Two pair",c};
    if (gsz[0]==2) {
        std::vector<int> tb={grp[0]};
        for (int i=1;i<(int)grp.size();i++) tb.push_back(grp[i]);
        return {1,tb,"One pair",c};
    }
    return {0,vals,"High card",c};
}

static int compareEval(const HandResult& a, const HandResult& b) {
    if (a.rank != b.rank) return a.rank - b.rank;
    int n = (int)std::max(a.tiebreak.size(), b.tiebreak.size());
    for (int i = 0; i < n; ++i) {
        int av = i<(int)a.tiebreak.size()?a.tiebreak[i]:0;
        int bv = i<(int)b.tiebreak.size()?b.tiebreak[i]:0;
        if (av != bv) return av - bv;
    }
    return 0;
}

static HandResult bestOf7(const std::vector<Card>& seven) {
    HandResult best; best.rank = -1;
    for (int a=0;a<7;a++) for (int b=a+1;b<7;b++) for (int cc=b+1;cc<7;cc++)
    for (int d=cc+1;d<7;d++) for (int e=d+1;e<7;e++) {
        std::vector<Card> combo = {seven[a],seven[b],seven[cc],seven[d],seven[e]};
        HandResult hr = evalFive(combo);
        if (best.rank < 0 || compareEval(hr, best) > 0) best = hr;
    }
    return best;
}

// ─── Game State ───────────────────────────────────────────────────────────────

static std::vector<Card> g_board(5), g_h1(2), g_h2(2);

static std::string cardKey(const Card& c) { return c.rank + c.suit; }

static std::string cardsToJSON(const std::vector<Card>& cards) {
    std::string s = "[";
    for (int i=0;i<(int)cards.size();i++) {
        if (i) s += ",";
        s += "{\"rank\":\"" + cards[i].rank + "\",\"suit\":\"" + cards[i].suit + "\"}";
    }
    s += "]";
    return s;
}

// ─── Exported Functions ───────────────────────────────────────────────────────

// Deal a fresh random round. Returns JSON with board, h1, h2.
std::string dealRandom() {
    auto deck = makeDeck();
    shuffleDeck(deck);
    for (int i=0;i<5;i++) g_board[i] = deck[i];
    g_h1 = {deck[5], deck[6]};
    g_h2 = {deck[7], deck[8]};

    std::string r = "{";
    r += "\"board\":" + cardsToJSON(g_board) + ",";
    r += "\"h1\":"   + cardsToJSON(g_h1)    + ",";
    r += "\"h2\":"   + cardsToJSON(g_h2);
    r += "}";
    return r;
}

// Deal with custom cards. Pass JSON array of 9 card strings:
// [b0,b1,b2,b3,b4, h1a,h1b, h2a,h2b]
// Any empty string "" means "fill randomly".
// Card strings are like "AS", "10H", "KD", "2C"
std::string dealCustom(const std::string& jsonArr) {
    // Parse simple JSON array of strings
    std::vector<std::string> keys;
    std::string cur;
    bool inStr = false;
    for (char ch : jsonArr) {
        if (ch=='"') { inStr=!inStr; if (!inStr && !cur.empty()) { keys.push_back(cur); cur=""; } }
        else if (inStr) cur += ch;
    }
    while ((int)keys.size() < 9) keys.push_back("");

    auto deck = makeDeck();
    shuffleDeck(deck);

    // Build lookup
    std::map<std::string, Card> lookup;
    for (auto& c : deck) lookup[cardKey(c)] = c;

    std::set<std::string> used;
    std::vector<Card> picked(9, {"","",0});

    for (int i=0;i<9;i++) {
        if (!keys[i].empty()) {
            // rank = all but last char, suit = last char
            std::string k = keys[i];
            if (lookup.count(k) && !used.count(k)) {
                picked[i] = lookup[k];
                used.insert(k);
            }
        }
    }

    // Fill blanks
    int ri = 0;
    for (auto& c : picked) {
        if (c.rank.empty()) {
            while (ri < (int)deck.size() && used.count(cardKey(deck[ri]))) ri++;
            if (ri < (int)deck.size()) { c = deck[ri]; used.insert(cardKey(c)); ri++; }
        }
    }

    for (int i=0;i<5;i++) g_board[i] = picked[i];
    g_h1 = {picked[5], picked[6]};
    g_h2 = {picked[7], picked[8]};

    std::string r = "{";
    r += "\"board\":" + cardsToJSON(g_board) + ",";
    r += "\"h1\":"   + cardsToJSON(g_h1)    + ",";
    r += "\"h2\":"   + cardsToJSON(g_h2);
    r += "}";
    return r;
}

// Evaluate the current state. Returns JSON result.
std::string evaluate() {
    std::vector<Card> all1(g_board), all2(g_board);
    all1.insert(all1.end(), g_h1.begin(), g_h1.end());
    all2.insert(all2.end(), g_h2.begin(), g_h2.end());

    HandResult r1 = bestOf7(all1);
    HandResult r2 = bestOf7(all2);
    int cmp = compareEval(r1, r2);
    int winner = cmp>0?1:cmp<0?2:0;

    // Which board indices are used by each player's best hand
    std::set<int> boardUsed;
    for (auto* r : {&r1, &r2})
        for (auto& bc : r->bestCards)
            for (int i=0;i<5;i++)
                if (cardKey(g_board[i])==cardKey(bc)) boardUsed.insert(i);

    auto handJSON = [&](const HandResult& r) {
        std::string s = "{";
        s += "\"name\":\"" + r.name + "\",";
        s += "\"rank\":" + std::to_string(r.rank) + ",";
        s += "\"bestCards\":" + cardsToJSON(r.bestCards);
        s += "}";
        return s;
    };

    std::string bu = "[";
    bool first = true;
    for (int i : boardUsed) { if (!first) bu+=","; bu+=std::to_string(i); first=false; }
    bu += "]";

    std::string res = "{";
    res += "\"winner\":" + std::to_string(winner) + ",";
    res += "\"r1\":" + handJSON(r1) + ",";
    res += "\"r2\":" + handJSON(r2) + ",";
    res += "\"boardUsed\":" + bu;
    res += "}";
    return res;
}

// ─── Bindings ─────────────────────────────────────────────────────────────────

EMSCRIPTEN_BINDINGS(poker) {
    emscripten::function("dealRandom",  &dealRandom);
    emscripten::function("dealCustom",  &dealCustom);
    emscripten::function("evaluate",    &evaluate);
}
