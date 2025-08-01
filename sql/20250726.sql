ALTER TABLE "Play" ADD "first_played" DATE DEFAULT NULL;
ALTER TABLE "Play" ADD "last_played"  DATE DEFAULT NULL;

UPDATE "Play" SET "first_played" = (SELECT "timestamp" FROM "Plays" WHERE "Plays"."id" = "Play"."id" ORDER BY "timestamp" ASC  LIMIT 1);
UPDATE "Play" SET "last_played"  = (SELECT "timestamp" FROM "Plays" WHERE "Plays"."id" = "Play"."id" ORDER BY "timestamp" DESC LIMIT 1);

DROP VIEW "Metadata";
CREATE VIEW "Metadata" AS
	SELECT
		"Track"."id"          AS "id",
		"Track"."path"        AS "path",
		"Track"."sub"         AS "sub",
		"Rating"."rating"     AS "rating",
		"Play"."plays"        AS "play_count",
		"Play"."skips"        AS "skip_count",
		"Play"."duration"     AS "play_duration",
		"Play"."first_played" AS "first_played",
		"Play"."last_played"  AS "last_played"
	FROM "Track"
	LEFT JOIN "Rating" ON "Track"."id" = "Rating"."id"
	LEFT JOIN "Play"   ON "Track"."id" = "Play"."id";

DROP TRIGGER "Plays_insert";
CREATE TRIGGER "Plays_insert"
	AFTER INSERT ON "Plays"
	BEGIN
  		INSERT INTO "Play" ("id","plays","skips","duration","first_played","last_played") VALUES (
  			NEW."id",
  			(NEW."ratio" >= 0.5 OR NEW."duration" > 90),
  			(NEW."ratio" <= 0.95),
  			NEW."duration",
  			CURRENT_TIMESTAMP,
  			CURRENT_TIMESTAMP
  		) ON CONFLICT DO UPDATE SET
  			"plays"       = "plays" + (NEW."ratio" >= 0.5 OR NEW."duration" > 180),
  			"skips"       = "skips" + (NEW."ratio" <= 0.95),
  			"duration"    = "duration" + NEW."duration",
  			"last_played" = CURRENT_TIMESTAMP;
	END;

UPDATE "Rating" SET "rating" = 1 WHERE "rating" = 0;
UPDATE "Rating" SET "rating" = ("rating"-3)*(1531530000/5 - (-1531530000)/5);
UPDATE "Rating" SET "rating" = "rating" + IF("rating" >= 0,1,-1);
