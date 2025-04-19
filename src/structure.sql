CREATE TABLE IF NOT EXISTS "Track" (
	"path" TEXT NOT NULL,
	"sub"  INT NOT NULL,
	"id" INTEGER PRIMARY KEY
);

CREATE TABLE IF NOT EXISTS "Rating" (
	"id" INT NOT NULL PRIMARY KEY,
	"rating" INT NOT NULL,
	FOREIGN KEY ("id") REFERENCES "Track" ("id")
) WITHOUT ROWID;

CREATE TABLE IF NOT EXISTS "Play" (
	"id" INT NOT NULL PRIMARY KEY,
	"plays" INT NOT NULL DEFAULT 0,
	"skips" INT NOT NULL DEFAULT 0,
	"duration" INT NOT NULL DEFAULT 0,
	FOREIGN KEY ("id") REFERENCES "Track" ("id")
) WITHOUT ROWID;

CREATE TABLE IF NOT EXISTS "Plays" (
	"id" INT NOT NULL,
	"timestamp" DATE NOT NULL DEFAULT CURRENT_TIMESTAMP,
	"duration" INT NOT NULL DEFAULT 0,
	"ratio" REAL NOT NULL DEFAULT 0.0,
	FOREIGN KEY ("id") REFERENCES "Track" ("id")
);

CREATE TABLE IF NOT EXISTS "PlaylistAdds" (
	"playlist_id" INT NOT NULL,
	"track_id" INT NOT NULL,
	"timestamp" DATE NOT NULL DEFAULT CURRENT_TIMESTAMP,
	PRIMARY KEY ("playlist_id","track_id"),
	FOREIGN KEY ("track_id") REFERENCES "Track" ("id")
) WITHOUT ROWID;

CREATE TABLE IF NOT EXISTS "PlaylistRemovals" (
	"playlist_id" INT NOT NULL,
	"track_id" INT NOT NULL,
	"timestamp" DATE NOT NULL DEFAULT CURRENT_TIMESTAMP,
	PRIMARY KEY ("playlist_id","track_id"),
	FOREIGN KEY ("track_id") REFERENCES "Track" ("id")
) WITHOUT ROWID;



CREATE UNIQUE INDEX IF NOT EXISTS "Track_key"  ON "Track" ("path","sub");



CREATE VIEW IF NOT EXISTS "Metadata" AS
	SELECT
		"Track"."id"      AS "id",
		"Track"."path"    AS "path",
		"Track"."sub"     AS "sub",
		"Rating"."rating" AS "rating",
		"Play"."plays"    AS "play_count",
		"Play"."skips"    AS "skip_count",
		"Play"."duration" AS "play_duration"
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
				T."sub" = NEW."sub"
			ON CONFLICT DO UPDATE SET
				"duration" = NEW."duration",
				"ratio" = NEW."ratio";
	END;

CREATE TRIGGER IF NOT EXISTS "Plays_insert"
	AFTER INSERT ON "Plays"
	BEGIN
  		INSERT INTO "Play" ("id","plays","skips","duration") VALUES (
  			NEW."id",
  			(NEW."ratio" >= 0.5 OR NEW."duration" > 120),
  			(NEW."ratio" <= 0.95),
  			NEW."duration"
  		) ON CONFLICT DO UPDATE SET
  			"plays"    = "plays"+(NEW."ratio" >= 0.5 OR NEW."duration" > 180),
  			"skips"    = "skips"+(NEW."ratio" <= 0.95),
  			"duration" = "duration"+NEW."duration";
	END;
