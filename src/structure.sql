-- Note: This file will be executed every time the plugin is loaded (at start).

-- Mapping between (path,sub) and id. Both of these should uniquely identifying a track.
CREATE TABLE IF NOT EXISTS "Track" (
	"path" TEXT NOT NULL,    -- The track's URI path.
	"sub"  INT  NOT NULL,    -- The track's subtrack number.
	"id" INTEGER PRIMARY KEY -- The internal id of the track in the database. Note that this field becomes the row id in sqlite, but must be explicitly defined so that it can be used as a FOREIGN KEY.
);

-- Rating data for each track.
CREATE TABLE IF NOT EXISTS "Rating" (
	"id"     INT NOT NULL PRIMARY KEY,
	"rating" INT NOT NULL,
	FOREIGN KEY ("id") REFERENCES "Track" ("id")
) WITHOUT ROWID;

-- Play statistics for each track.
-- Note: This table only contains cached values calculated from "Plays".
CREATE TABLE IF NOT EXISTS "Play" (
	"id"           INT  NOT NULL PRIMARY KEY,
	"plays"        INT  NOT NULL DEFAULT 0,   -- Number of plays.
	"skips"        INT  NOT NULL DEFAULT 0,   -- Number of skips.
	"duration"     REAL NOT NULL DEFAULT 0.0, -- Total play length (in seconds).
	"first_played" DATE DEFAULT NULL,
	"last_played"  DATE DEFAULT NULL,
	FOREIGN KEY ("id") REFERENCES "Track" ("id")
) WITHOUT ROWID;

CREATE TABLE IF NOT EXISTS "Plays" (
	"id"        INT  NOT NULL,
	"timestamp" DATE NOT NULL DEFAULT CURRENT_TIMESTAMP, -- When the track was played.
	"duration"  REAL NOT NULL,                           -- How many seconds was played.
	"ratio"     REAL NOT NULL,                           -- How much of the song was played.
	FOREIGN KEY ("id") REFERENCES "Track" ("id")
);

CREATE TABLE IF NOT EXISTS "PlaylistAdds" (
	"playlist_id" INT  NOT NULL,
	"track_id"    INT  NOT NULL,
	"timestamp"   DATE NOT NULL DEFAULT CURRENT_TIMESTAMP,
	PRIMARY KEY ("playlist_id","track_id"),
	FOREIGN KEY ("track_id") REFERENCES "Track" ("id")
) WITHOUT ROWID;

CREATE TABLE IF NOT EXISTS "PlaylistRemovals" (
	"playlist_id" INT  NOT NULL,
	"track_id"    INT  NOT NULL,
	"timestamp"   DATE NOT NULL DEFAULT CURRENT_TIMESTAMP,
	PRIMARY KEY ("playlist_id","track_id"),
	FOREIGN KEY ("track_id") REFERENCES "Track" ("id")
) WITHOUT ROWID;



CREATE UNIQUE INDEX IF NOT EXISTS "Track_key"  ON "Track" ("path","sub");



CREATE VIEW IF NOT EXISTS "Metadata" AS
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

CREATE VIEW IF NOT EXISTS "PlaysData" AS
	SELECT
		"Track"."id"       AS "id",
		"Track"."path"     AS "path",
		"Track"."sub"      AS "sub",
		"Plays"."timestamp"AS "timestamp",
		"Plays"."duration" AS "duration",
		"Plays"."ratio"    AS "ratio"
	FROM "Track"
	LEFT JOIN "Plays" ON "Track"."id" = "Plays"."id";



CREATE TRIGGER IF NOT EXISTS "Metadata_update_rating"
	INSTEAD OF UPDATE OF "rating" ON "Metadata"
	BEGIN
  		INSERT INTO "Rating" ("id","rating") VALUES (NEW."id",NEW."rating") ON CONFLICT DO UPDATE SET "rating" = excluded."rating";
	END;

CREATE TRIGGER IF NOT EXISTS "Metadata_insert"
	INSTEAD OF INSERT ON "Metadata"
	BEGIN
		INSERT INTO "Track" ("path","sub") SELECT NEW."path",NEW."sub" ON CONFLICT DO NOTHING;
		INSERT INTO "Rating"("id","rating")
			SELECT T."id",NEW."rating" FROM "Track" T
			WHERE
				NEW."rating" IS NOT NULL AND
				T."path" = NEW."path" AND
				T."sub" = NEW."sub"
			ON CONFLICT DO UPDATE SET
				"rating" = NEW."rating";
	END;

CREATE TRIGGER IF NOT EXISTS "PlaysData_insert"
	INSTEAD OF INSERT ON "PlaysData"
	BEGIN
		INSERT INTO "Track"("path","sub") SELECT NEW."path",NEW."sub" ON CONFLICT DO NOTHING;
		INSERT INTO "Plays"("id","duration","ratio")
			SELECT T."id",NEW."duration",NEW."ratio" FROM "Track" T
			WHERE
				NEW."duration" IS NOT NULL AND
				NEW."ratio" IS NOT NULL AND
				T."path" = NEW."path" AND
				T."sub" = NEW."sub";
	END;

-- Updates the cached values of "Play".
-- This trigger contains the calculation that determine what counts as a play and a skip.
-- An user can "easily" change this trigger to get a different method of measure.
CREATE TRIGGER IF NOT EXISTS "Plays_insert"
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
