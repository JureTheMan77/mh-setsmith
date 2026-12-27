//
// Two items the hunter combines into a third.
//

#ifndef MHFU_ASS_DB_COMBINATION_H
#define MHFU_ASS_DB_COMBINATION_H

namespace game {
    struct combination {
        int first; // item indexes, the smaller one first
        int second;
        int result;
        int chance; // in percent, without books and skills
        int least; // of the result
        int most;
        bool alchemy; // needs the skill or its book
    };
}

#endif //MHFU_ASS_DB_COMBINATION_H
