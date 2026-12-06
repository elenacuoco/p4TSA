"""--max-skipped N: the run fails when more than N tests are skipped, so that a
missing optional package (PyWavelets) cannot skip its tests unnoticed."""


def pytest_addoption(parser):
    parser.addoption("--max-skipped", type=int, default=None, metavar="N",
                     help="fail the run when more than N tests are skipped")


def pytest_sessionfinish(session):
    limit = session.config.getoption("--max-skipped")
    reporter = session.config.pluginmanager.get_plugin("terminalreporter")
    if limit is None or reporter is None:
        return
    skipped = len(reporter.stats.get("skipped", []))
    if skipped > limit and session.exitstatus == 0:
        reporter.write_line("%d tests skipped, more than --max-skipped %d" % (skipped, limit), red=True)
        session.exitstatus = 1
