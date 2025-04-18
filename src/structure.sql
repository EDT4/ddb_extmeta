CREATE TABLE IF NOT EXISTS "Track" (
	"name" TEXT NOT NULL,
	"track" INT NOT NULL,
	"id" INTEGER PRIMARY KEY
);
CREATE TABLE IF NOT EXISTS "Rating" (
	"id" INT NOT NULL PRIMARY KEY,
	"rating" INT NOT NULL,
	FOREIGN KEY ("id") REFERENCES "Track" ("id")
) WITHOUT ROWID;
CREATE TABLE IF NOT EXISTS "Play" (
	"id" INT NOT NULL PRIMARY KEY,
	"count" INT NOT NULL DEFAULT 1,
	"duration" INT NOT NULL DEFAULT 0,
	FOREIGN KEY ("id") REFERENCES "Track" ("id")
) WITHOUT ROWID;
CREATE TABLE IF NOT EXISTS "Plays" (
	"id" INT NOT NULL PRIMARY KEY,
	"timestamp" DATE NOT NULL DEFAULT CURRENT_TIMESTAMP,
	FOREIGN KEY ("id") REFERENCES "Track" ("id")
) WITHOUT ROWID;
CREATE TABLE IF NOT EXISTS "Skip" (
	"id" INT NOT NULL PRIMARY KEY,
	"count" INT NOT NULL DEFAULT 1,
	FOREIGN KEY ("id") REFERENCES "Track" ("id")
) WITHOUT ROWID;
CREATE TABLE IF NOT EXISTS "Skips" (
	"id" INT NOT NULL PRIMARY KEY,
	"timestamp" DATE NOT NULL DEFAULT CURRENT_TIMESTAMP,
	FOREIGN KEY ("id") REFERENCES "Track" ("id")
) WITHOUT ROWID;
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
CREATE UNIQUE INDEX IF NOT EXISTS "Track_key"  ON "Track" ("name","track");
CREATE VIEW IF NOT EXISTS "Metadata" AS
	SELECT
		"Track"."id"      AS "id",
		"Track"."name"    AS "name",
		"Track"."track"   AS "track",
		"Rating"."rating" AS "rating",
		"Play"."count"    AS "play_count",
		"Play"."duration" AS "duration",
		"Skip"."count"    AS "skip_count"
	FROM "Track"
	LEFT JOIN "Rating" ON "Track"."id" = "Rating"."id"
	LEFT JOIN "Play"   ON "Track"."id" = "Play"."id"
	LEFT JOIN "Skip"   ON "Track"."id" = "Skip"."id";
CREATE TRIGGER IF NOT EXISTS "Metadata_update_rating"
	INSTEAD OF UPDATE OF "rating" ON "Metadata"
	BEGIN
  		INSERT INTO "Rating" ("id","rating") VALUES (NEW."id",NEW."rating") ON CONFLICT DO UPDATE SET "rating" = excluded."rating";
	END;
CREATE TRIGGER IF NOT EXISTS "Metadata_insert"
INSTEAD OF INSERT ON "Metadata"
BEGIN
	INSERT INTO "Track" ("name","track")          SELECT NEW."name",NEW."track"                              ;
	INSERT INTO "Rating"("id","rating")           SELECT last_insert_rowid(),NEW."rating"                    WHERE NEW."rating"     IS NOT NULL;
	INSERT INTO "Play"  ("id","count","duration") SELECT last_insert_rowid(),NEW."play_count",NEW."duration" WHERE NEW."play_count" IS NOT NULL OR NEW."duration" IS NOT NULL;
	INSERT INTO "Skip"  ("id","count")            SELECT last_insert_rowid(),NEW."skip_count"                WHERE NEW."skip_count" IS NOT NULL;
END;
