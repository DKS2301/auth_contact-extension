-- =========================
-- Create dedicated schema
-- =========================
CREATE SCHEMA IF NOT EXISTS auth_contact;

-- Table to store user contact info
CREATE TABLE IF NOT EXISTS auth_contact.user_contact_info (
    role_oid OID PRIMARY KEY ,
    email TEXT,
    phone TEXT,
    created_at TIMESTAMP DEFAULT now(),
    updated_at TIMESTAMP DEFAULT now()
);

-- =========================
-- Functions
-- =========================

-- Function to create user with contact info (superuser only)
CREATE OR REPLACE FUNCTION auth_contact.create_user_with_contact(
    username TEXT,
    password TEXT,
    email TEXT,
    phone TEXT
)
RETURNS VOID
AS 'MODULE_PATHNAME', 'create_user_with_contact'
LANGUAGE C STRICT;

-- Function to fetch user contact info (accessible to all users)
CREATE OR REPLACE FUNCTION auth_contact.get_user_contact(
    username TEXT
)
RETURNS TABLE(email TEXT, phone TEXT)
AS 'MODULE_PATHNAME', 'get_user_contact'
LANGUAGE C STRICT;

-- Function to update user contact info (superuser only)
CREATE OR REPLACE FUNCTION auth_contact.update_user_contact(
    username TEXT,
    new_email TEXT,
    new_phone TEXT
)
RETURNS BOOLEAN
AS 'MODULE_PATHNAME', 'update_user_contact'
LANGUAGE C STRICT;

-- Function to list available functions (helper, superuser only)
CREATE OR REPLACE FUNCTION auth_contact.help()
RETURNS TABLE(signature TEXT, description TEXT)
LANGUAGE SQL
AS $$
    SELECT 'create_user_with_contact(username TEXT, password TEXT, email TEXT, phone TEXT)',
           'Create a new PostgreSQL role with email and phone'
    UNION ALL
    SELECT 'get_user_contact(username TEXT)',
           'Fetch email and phone for a given role'
    UNION ALL
    SELECT 'update_user_contact(username TEXT, new_email TEXT, new_phone TEXT)',
           'Update email/phone (superuser only)';
$$;