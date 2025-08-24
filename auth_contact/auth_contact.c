/* auth_contact.c */

#include "postgres.h"
#include "fmgr.h"
#include "miscadmin.h"
#include "tcop/utility.h"
#include "commands/user.h"
#include "executor/spi.h"
#include "utils/builtins.h"
#include "utils/lsyscache.h"
#include "catalog/pg_type.h"
#include "funcapi.h"

PG_MODULE_MAGIC;

/* Hook storage */
static ProcessUtility_hook_type prev_ProcessUtility_hook = NULL;

/* Forward declarations */
static void auth_contact_ProcessUtility(PlannedStmt *pstmt,
                                           const char *queryString,
                                           bool readOnlyTree,
                                           ProcessUtilityContext context,
                                           ParamListInfo params,
                                           QueryEnvironment *queryEnv,
                                           DestReceiver *dest,
                                           QueryCompletion *qc);

/* =======================
 * get_user_contact
 * Returns (email, phone) for a given username
 * ======================= */
PG_FUNCTION_INFO_V1(get_user_contact);

Datum
get_user_contact(PG_FUNCTION_ARGS)
{
    text *username_txt;
    char *uname;
    char *query;
    int ret;
    TupleDesc tupdesc;
    Datum values[2];
    bool nulls[2] = {true, true};
    SPITupleTable *tuptable;
    HeapTuple tuple;

    username_txt = PG_GETARG_TEXT_PP(0);
    uname = text_to_cstring(username_txt);

    if (SPI_connect() != SPI_OK_CONNECT)
        elog(ERROR, "SPI_connect failed");

    query = psprintf(
        "SELECT u.email, u.phone FROM auth_contact.user_contact_info u "
        "JOIN pg_authid a ON u.role_oid = a.oid "
        "WHERE a.rolname = %s",
        quote_literal_cstr(uname)
    );

    ret = SPI_execute(query, true, 0);
    pfree(query);

    if (ret != SPI_OK_SELECT)
    {
        SPI_finish();
        elog(ERROR, "SPI_execute failed");
    }

    if (get_call_result_type(fcinfo, NULL, &tupdesc) != TYPEFUNC_COMPOSITE)
        elog(ERROR, "return type must be a row type");

    if (SPI_processed > 0)
    {
        tuptable = SPI_tuptable;
        tuple = tuptable->vals[0];

        values[0] = SPI_getbinval(tuple, tuptable->tupdesc, 1, &nulls[0]);
        values[1] = SPI_getbinval(tuple, tuptable->tupdesc, 2, &nulls[1]);
    }
    else
    {
        values[0] = CStringGetTextDatum("");
        values[1] = CStringGetTextDatum("");
        nulls[0] = nulls[1] = true;
    }

    SPI_finish();
    return HeapTupleGetDatum(heap_form_tuple(tupdesc, values, nulls));
}

/* =======================
 * create_user_with_contact
 * Creates user with email/phone
 * ======================= */
PG_FUNCTION_INFO_V1(create_user_with_contact);

Datum
create_user_with_contact(PG_FUNCTION_ARGS)
{
    text *username_txt;
    text *password_txt;
    text *email_txt;
    text *phone_txt;

    char *uname;
    char *pass;
    char *email;
    char *phone;
    char *query;
    int ret;
    ProcessUtility_hook_type saved_hook;

    username_txt = PG_GETARG_TEXT_PP(0);
    password_txt = PG_GETARG_TEXT_PP(1);
    email_txt    = PG_GETARG_TEXT_PP(2);
    phone_txt    = PG_GETARG_TEXT_PP(3);

    uname = text_to_cstring(username_txt);
    pass  = text_to_cstring(password_txt);
    email = text_to_cstring(email_txt);
    phone = text_to_cstring(phone_txt);

    if (SPI_connect() != SPI_OK_CONNECT)
        elog(ERROR, "SPI_connect failed");

    /* CREATE ROLE safely using proper quoting */
    query = psprintf(
        "CREATE ROLE %s LOGIN PASSWORD %s;",
        quote_identifier(uname),
        quote_literal_cstr(pass)
    );

    /* Temporarily disable the hook to avoid recursion */
    saved_hook = ProcessUtility_hook;
    ProcessUtility_hook = NULL;

    ret = SPI_execute(query, false, 0);

    /* Restore hook */
    ProcessUtility_hook = saved_hook;

    if (ret != SPI_OK_UTILITY)
    {
        SPI_finish();
        elog(ERROR, "Failed to create role");
    }
    pfree(query);

    /* Insert/update contact info */
    query = psprintf(
        "INSERT INTO auth_contact.user_contact_info (role_oid, email, phone) "
        "SELECT oid, %s, %s FROM pg_authid WHERE rolname = %s "
        "ON CONFLICT (role_oid) DO UPDATE "
        "SET email = EXCLUDED.email, phone = EXCLUDED.phone;",
        quote_literal_cstr(email),
        quote_literal_cstr(phone),
        quote_literal_cstr(uname)
    );

    ret = SPI_execute(query, false, 0);
    if (ret < 0)
    {
        SPI_finish();
        elog(ERROR, "Failed to insert contact info");
    }
    pfree(query);

    SPI_finish();
    PG_RETURN_BOOL(true);
}

/* =======================
 * update_user_contact
 * Update email/phone for existing user (superuser only)
 * ======================= */
PG_FUNCTION_INFO_V1(update_user_contact);

Datum
update_user_contact(PG_FUNCTION_ARGS)
{
    text *username_txt;
    text *email_txt;
    text *phone_txt;
    char *uname;
    char *email;
    char *phone;
    char *query;
    int ret;
    if (!superuser())
    ereport(ERROR,
            (errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
             errmsg("only superuser can update user contact info")));


    if (!superuser())
        elog(ERROR, "Only superusers can update contact info");

    username_txt = PG_GETARG_TEXT_PP(0);
    email_txt    = PG_GETARG_TEXT_PP(1);
    phone_txt    = PG_GETARG_TEXT_PP(2);

    uname = text_to_cstring(username_txt);
    email = text_to_cstring(email_txt);
    phone = text_to_cstring(phone_txt);

    if (SPI_connect() != SPI_OK_CONNECT)
        elog(ERROR, "SPI_connect failed");

    query = psprintf(
        "INSERT INTO auth_contact.user_contact_info (role_oid, email, phone) "
        "SELECT oid, %s, %s FROM pg_authid WHERE rolname = %s "
        "ON CONFLICT (role_oid) DO UPDATE "
        "SET email = EXCLUDED.email, phone = EXCLUDED.phone;",
        quote_literal_cstr(email),
        quote_literal_cstr(phone),
        quote_literal_cstr(uname)
    );

    ret = SPI_execute(query, false, 0);
    if (ret < 0)
    {
        SPI_finish();
        elog(ERROR, "Failed to update contact info");
    }
    pfree(query);

    SPI_finish();
    PG_RETURN_BOOL(true);
}

/* =======================
 * Hook: prevent direct CREATE ROLE/USER
 * ======================= */
static void
auth_contact_ProcessUtility(PlannedStmt *pstmt,
                               const char *queryString,
                               bool readOnlyTree,
                               ProcessUtilityContext context,
                               ParamListInfo params,
                               QueryEnvironment *queryEnv,
                               DestReceiver *dest,
                               QueryCompletion *qc)
{
    Node *parsetree = pstmt->utilityStmt;

    if (IsA(parsetree, CreateRoleStmt))
    {
        ereport(ERROR,
                (errcode(ERRCODE_INSUFFICIENT_PRIVILEGE),
                 errmsg("Direct CREATE ROLE/USER is disabled. Use create_user_with_contact() function instead."),
                 errhint("Use SELECT auth_contact.create_user_with_contact('username','password','email','phone');")));
    }

    if (prev_ProcessUtility_hook)
        prev_ProcessUtility_hook(pstmt, queryString, readOnlyTree,
                                 context, params, queryEnv, dest, qc);
    else
        standard_ProcessUtility(pstmt, queryString, readOnlyTree,
                                context, params, queryEnv, dest, qc);
}

/* =======================
 * Module load/unload
 * ======================= */
void _PG_init(void)
{
    prev_ProcessUtility_hook = ProcessUtility_hook;
    ProcessUtility_hook = auth_contact_ProcessUtility;
}

void _PG_fini(void)
{
    ProcessUtility_hook = prev_ProcessUtility_hook;
}
