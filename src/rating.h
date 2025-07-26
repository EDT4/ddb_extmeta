#ifndef __DDB_EXTMETA_RATING_H
#define __DDB_EXTMETA_RATING_H

#include <deadbeef/deadbeef.h>
#include <stdbool.h>

//Ratings are in the range -1531530000 to 1531530000 inclusive.
//This number is chosen due its divisors.
//
//Table for the values from 1 to 5:
//  1: (-4/5)*1531530000 - 1 = -1225224001
//  2: (-2/5)*1531530000 - 1 = -612612001
//  3:  (0/5)*1531530000     = 0
//  4:  (2/5)*1531530000 + 1 = 612612001
//  5:  (4/5)*1531530000 + 1 = 1225224001
//
//Table for the values from 0 to 10:
//  0: (-5/5)*1531530000 = -1531530000
//  1: (-4/5)*1531530000 = -1225224000
//  2: (-3/5)*1531530000 = -918918000
//  3: (-2/5)*1531530000 = -612612000
//  4: (-1/5)*1531530000 = -306306000
//  5:  (0/5)*1531530000 = 0
//  6:  (1/5)*1531530000 = 306306000
//  7:  (2/5)*1531530000 = 612612000
//  8:  (3/5)*1531530000 = 918918000
//  9:  (4/5)*1531530000 = 1225224000
//  10: (5/5)*1531530000 = 1531530000

#define RATING_INVALID 2147483647
#define RATING_MIN -1531530000
#define RATING_MAX  1531530000

#define RATING1 -1225224001
#define RATING2 -612612001
#define RATING3 1
#define RATING4 612612001
#define RATING5 1225224001

#define RATING_SCALE(rating,mid,max) (rating/(RATING_MAX/max - RATING_MIN/max) + mid)
#define RATING_5SCALE(rating) RATING_SCALE(rating,3,5)
#define RATING_10SCALE(rating) RATING_SCALE(rating,5,10)

#define RATING_FROM_SCALE(rating,mid,max) ((rating-mid) * (RATING_MAX/max - RATING_MIN/max))
#define RATING_FROM_5SCALE(rating) (add_sign(RATING_FROM_SCALE(rating,3,5)))

inline bool is_rating_valid(int rating){
	return RATING_MIN <= rating && rating <= RATING_MAX;
}

inline size_t rating_star_index(int rating){
	return RATING_10SCALE(rating) + (rating%306306000 != 0);
}

extern const char* const rating_stars_fixed[11];
extern const char* const rating_stars[11];
extern DB_plugin_action_t rating_action_list;

#endif
