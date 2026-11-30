options gen2

require dastest/suite

var g_passed : int
var g_failed : int
var g_errors : int

[export]
def dn_run_test_file(file : string; project : string) : void {
    var inscope ctx <- SuiteCtx(dastestRoot = "{get_das_root()}/dastest", projectPath = project)
    let res = test_file(file, ctx)
    g_passed += res.passed
    g_failed += res.failed
    g_errors += res.errors
}

[export]
def dn_finish_tests() : void {
    print("\n--- DAS test results: {g_passed} passed, {g_failed} failed, {g_errors} errors ---\n")
    if (g_failed + g_errors > 0) {
        panic("DAS tests failed")
    }
}
