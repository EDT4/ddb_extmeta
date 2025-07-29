#ifndef __DDB_EXTMETA_RATING_H
#define __DDB_EXTMETA_RATING_H

#include <deadbeef/deadbeef.h>
#include <stdbool.h>

//Ratings are in the range -1531530000 to 1531530000 inclusive.
//This number is chosen due its divisors.

#define RATING_INVALID 2147483647
#define RATING_MIN -1531530000
#define RATING_MAX  1531530000

//Table of values from 1 to 5:
#define RATING1_5 -1225224001 // = (-4/5)*1531530000 - 1
#define RATING2_5 -612612001  // = (-2/5)*1531530000 - 1
#define RATING3_5 1           // =  (0/5)*1531530000 + 1
#define RATING4_5 612612001   // =  (2/5)*1531530000 + 1
#define RATING5_5 1225224001  // =  (4/5)*1531530000 + 1

//Table of values from 0 to 10:
#define RATING0_10  -1531530000 //  = (-5/5)*1531530000
#define RATING1_10  -1225224000 //  = (-4/5)*1531530000
#define RATING2_10  -918918000  //  = (-3/5)*1531530000
#define RATING3_10  -612612000  //  = (-2/5)*1531530000
#define RATING4_10  -306306000  //  = (-1/5)*1531530000
#define RATING5_10  0           //  =  (0/5)*1531530000
#define RATING6_10  306306000   //  =  (1/5)*1531530000
#define RATING7_10  612612000   //  =  (2/5)*1531530000
#define RATING8_10  918918000   //  =  (3/5)*1531530000
#define RATING9_10  1225224000  //  =  (4/5)*1531530000
#define RATING10_10 1531530000  //  =  (5/5)*1531530000

#define RATING_SCALE(rating,mid,max) (rating/(RATING_MAX/max - RATING_MIN/max) + mid)
#define RATING_5SCALE(rating) RATING_SCALE(rating,3,5)

#define RATING_FROM_SCALE(rating,mid,max) ((rating-mid) * (RATING_MAX/max - RATING_MIN/max))
#define RATING_FROM_5SCALE(rating) (add_sign(RATING_FROM_SCALE(rating,3,5)))

/**
 * Whether the given argument is a valid rating value.
 */
inline bool is_rating_valid(int rating){
	return RATING_MIN <= rating && rating <= RATING_MAX;
}

/**
 * The index in `rating_stars_fixed` and rating_stars` for representing the given rating.
 */
inline size_t rating_star_index(int rating){
	return RATING_SCALE(rating,5,10) + (rating%306306000 != 0);
}

extern const char* const rating_stars_fixed[11];
extern const char* const rating_stars[11];
extern DB_plugin_action_t rating_action_list;

/**
 * Sets the rating metadata of the given playlist item.
 * @param item
 * @param rating
 */
void item_rating_set(ddb_playItem_t *item,int rating);

/**
 * Removes the rating metadata of the given playlist item.
 * @param item
 */
void item_rating_unset(ddb_playItem_t *item);

#endif
