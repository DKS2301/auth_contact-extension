# auth_contact

A PostgreSQL extension that adds **email and phone number management** for database roles (users).  

The extension creates a structured schema (`auth_contact`) to store and manage user contact details, while ensuring proper access controls.  

---

## Features
- **Contact Storage**  
  Stores email and phone number for each database role in `auth_contact.user_contact_info`.

- **Helper Functions**  
  - `auth_contact.get_user_contact(username TEXT)` → Returns email and phone number.  
  - `auth_contact.update_user_contact(username TEXT, email TEXT, phone TEXT)` → Allows superusers to update contact info.  

- **Security Enforcement**  
  - Contact info is linked to `pg_authid.oid` (system role identifier).  
  - Superusers can update any user’s contact info.  
  - All users can only query contact info using `get_user_contact`.  
  - Direct access to `user_contact_info` is **restricted**.

---

## ⚙️ Installation
1. Clone the repo and build the extension:
   ```bash
   make clean
   make
   sudo make install
````

2. Enable the extension in PostgreSQL:

   ```sql
   CREATE SCHEMA auth_contact;
   CREATE EXTENSION pg_user_contact SCHEMA auth_contact;
   ```

---

## 🗄️ Schema Overview

```text
auth_contact
 ├── user_contact_info   (Stores oid → email, phone)
 ├── get_user_contact()  (User-facing function, READ-ONLY)
 └── update_user_contact() (Superuser-only, UPDATE contact info)
```

---

## 🔐 Permissions

* **Superusers** → Full control (insert/update).
* **All Users** → Can run `get_user_contact`.
* **Direct table access** → Denied for non-superusers.

---

## ✅ Current Status

* Contact information storage works reliably.
* Functions are permission controlled via `SECURITY DEFINER`.
* Superuser can insert/update, while non-superusers can only read through the safe wrapper function.

---

## ⚠️ Limitations

* PostgreSQL does not support **interactive prompting** during `CREATE ROLE` / `CREATE USER`.

  * Example:

    ```sql
    CREATE USER alice WITH PASSWORD 'xyz';
    -- ❌ Cannot trigger a prompt for email/phone
    ```
  * Instead, superuser must **explicitly call** `update_user_contact` after creating the role.

* This is due to PostgreSQL’s non-interactive, transactional design.

  * Hooks can validate or auto-fill data, but not prompt interactively.

---

## 🚀 Usage Examples

```sql
-- Add or update contact info (superuser only)
SELECT auth_contact.update_user_contact('alice', 'alice@example.com', '9876543210');

-- Fetch contact info (allowed for all)
SELECT auth_contact.get_user_contact('alice');
```

Output:

```text
    email         |   phone
------------------+-----------
 alice@example.com | 9876543210
```

---

## 📖 Future Improvements

* Event trigger to **enforce mandatory contact info** on `CREATE ROLE`.
* Integration with auditing/logging for compliance.
* Optional REST API wrapper for external systems.

---

## 📜 License

MIT License

