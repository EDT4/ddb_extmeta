DROP TABLE "PlaylistAdds";
DROP TABLE "PlaylistRemovals";

-- ALTER TABLE "Plays" RENAME COLUMN "timestamp" TO "timestamp_old";
-- ALTER TABLE "Plays" ADD COLUMN "timestamp" BLOB NOT NULL DEFAULT (timespec_now());

-- Alter timestamp column in "Plays".

CREATE TABLE "PlaysNew" (
	"id"        INT      NOT NULL,
	"timestamp" BLOB     NOT NULL DEFAULT (timespec_now()),
	"duration"  REAL     NOT NULL,
	"ratio"     REAL     NOT NULL,
	FOREIGN KEY ("id") REFERENCES "Track" ("id")
);
INSERT INTO "PlaysNew" ("id","timestamp","duration","ratio") SELECT "id",timespec_from(CAST(strftime('%s',"timestamp") AS INTEGER),0),"duration","ratio" FROM "Plays";
DROP TRIGGER "PlaysData_insert";
DROP TRIGGER "Plays_insert";
DROP VIEW "PlaysData";
DROP TABLE "Plays";
ALTER TABLE "PlaysNew" RENAME TO "Plays";

-- Redefine the stuff related to "Plays".

CREATE VIEW "PlaysData" AS
	SELECT
		"Track"."id"       AS "id",
		"Track"."path"     AS "path",
		"Track"."sub"      AS "sub",
		"Plays"."timestamp"AS "timestamp",
		"Plays"."duration" AS "duration",
		"Plays"."ratio"    AS "ratio"
	FROM "Track"
	LEFT JOIN "Plays" ON "Track"."id" = "Plays"."id";

CREATE TRIGGER "PlaysData_insert"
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

CREATE TRIGGER "Plays_insert"
	AFTER INSERT ON "Plays"
	BEGIN
  		INSERT INTO "Play" ("id","plays","skips","duration","first_played","last_played") VALUES (
  			NEW."id",
  			(NEW."ratio" >= 0.5 OR NEW."duration" > 90),
  			(NEW."ratio" <= 0.95),
  			NEW."duration",
  			timespec_format(NEW."timestamp"),
  			timespec_format(NEW."timestamp")
  		) ON CONFLICT DO UPDATE SET
  			"plays"       = "plays" + (NEW."ratio" >= 0.5 OR NEW."duration" > 180),
  			"skips"       = "skips" + (NEW."ratio" <= 0.95),
  			"duration"    = "duration" + NEW."duration",
  			"last_played" = timespec_format(NEW."timestamp");
	END;

# Update incorrect timestamps.

UPDATE "Play" SET "first_played" = datetime("first_played",'localtime');
UPDATE "Play" SET "last_played" = datetime("last_played",'localtime');
