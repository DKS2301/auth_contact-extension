# PostgreSQL extension build configuration
PGFILEDESC = "User contact information collector for CREATE ROLE/USER"
MODULES = auth_contact
EXTENSION = auth_contact
DATA = auth_contact--1.0.sql

# PostgreSQL build infrastructure
PG_CONFIG = pg_config
PGXS := $(shell $(PG_CONFIG) --pgxs)
include $(PGXS)
