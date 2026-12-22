// The phrase engine: the grammar helpers that put a faction's words into messages (say_special and its noun twin), the
// phrases read from a faction's file, and the pact and pronoun words chosen by the leader's gender.
#pragma once

void say_special(char *dest, const char *src, int faction);
void say_noun(char *dest, const char *src, int faction);
char *get_phrase(int faction, int n);
char *get_noun_phrase(int faction, int n);
char *get_pact(int faction);
char *get_pacts(int faction);
char *get_pacts_2(int faction, int other);
char *get_pact_hood(int faction, int other);
char *get_his_her(int faction, int cap);
char *get_him_her(int faction, int cap);
char *get_he_she(int faction, int cap);

// The grammar a noun phrase's gender item gives ("M2", "f1", ...): gender 0 to 2 and plural 0 or 1. Both read their
// character whatever the other is, as the original does; any other character leaves 0.
int phrase_gender(const char *item);
int phrase_plural(const char *item);
