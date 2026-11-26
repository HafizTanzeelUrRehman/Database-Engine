#include "Auth/SHA256.h"
#include "Auth/AuthManager.h"
#include <iostream>
#include <cassert>
#include <filesystem>

using namespace std;

int main() {
    cout << "[TEST] Running SHA-256 and AuthManager verification..." << endl;

    // 1. Verify standard SHA-256 hash
    // "hello" -> 2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824
    string hello_hash = Auth::compute_sha256("hello");
    cout << "[TEST] SHA-256('hello') = " << hello_hash << endl;
    assert(hello_hash == "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824");

    // 2. Test AuthManager initialization
    string test_auth_file = "test_auth_temp.json";
    if (filesystem::exists(test_auth_file)) {
        filesystem::remove(test_auth_file);
    }

    {
        Auth::AuthManager auth(test_auth_file);
        assert(auth.is_setup_required() == true);
        assert(auth.user_count() == 0);

        // Setup root
        bool ok = auth.setup_initial_root("root", "adminPass123!");
        assert(ok == true);
        assert(auth.is_setup_required() == false);
        assert(auth.user_count() == 1);

        // Test bad password login
        Auth::SessionRecord bad_sess;
        assert(auth.authenticate("root", "wrongpassword", bad_sess) == false);

        // Test good password login
        Auth::SessionRecord good_sess;
        assert(auth.authenticate("root", "adminPass123!", good_sess) == true);
        assert(!good_sess.token.empty());
        assert(good_sess.username == "root");
        assert(good_sess.role == "admin");

        // Validate session
        Auth::SessionRecord check_sess;
        assert(auth.validate_session(good_sess.token, check_sess) == true);
        assert(check_sess.username == "root");

        // Create secondary user
        assert(auth.create_user("analyst", "analystPass456!", "read_only") == true);
        assert(auth.user_count() == 2);

        // Authenticate secondary user
        Auth::SessionRecord analyst_sess;
        assert(auth.authenticate("analyst", "analystPass456!", analyst_sess) == true);
        assert(analyst_sess.role == "read_only");

        // Invalidate session (logout)
        auth.invalidate_session(good_sess.token);
        assert(auth.validate_session(good_sess.token, check_sess) == false);
    }

    // 3. Test persistence across instances
    {
        Auth::AuthManager auth_reloaded(test_auth_file);
        assert(auth_reloaded.is_setup_required() == false);
        assert(auth_reloaded.user_count() == 2);

        Auth::SessionRecord sess;
        assert(auth_reloaded.authenticate("root", "adminPass123!", sess) == true);
        assert(auth_reloaded.authenticate("analyst", "analystPass456!", sess) == true);
    }

    if (filesystem::exists(test_auth_file)) {
        filesystem::remove(test_auth_file);
    }

    cout << "[TEST] All SHA-256 and AuthManager assertions PASSED successfully!" << endl;
    return 0;
}
