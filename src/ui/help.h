// The help front end (open_help and the help text of a technology, src/ui/help.c): the pure parts, kept apart so a
// test can check them without the game. See help.c.
#pragma once

// Which of help_tech_info's walks a mode makes. A mode below zero, the list mode, makes them all; the four panes of
// the New Tech window each make one: 0 the buildings, 1 the technologies, 2 the parts, 3 the social choices and the
// TECHHECK lines.
enum {
    HELP_WALK_PARTS = 1,       // the reactors, chassis, weapons, defenses, abilities and unit prototypes
    HELP_WALK_FACILITIES = 2,  // the base facilities and the secret projects
    HELP_WALK_SOCIAL = 4,      // the social choices and the records at 0x946020
    HELP_WALK_TECHS = 8,       // the technologies this one leads to
    HELP_WALK_TECHHECK = 16,   // the TECHHECK lines of the help file
};
int help_tech_info_walks(int mode);
