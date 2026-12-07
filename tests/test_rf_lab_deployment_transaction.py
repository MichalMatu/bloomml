import pytest

from tools.rf_lab_deployment_transaction import CandidateRejected, RollbackUnconfirmed, deploy


class FakeBackend:
    def __init__(self, *failures):
        self.failures = set(failures)
        self.calls = []

    def step(self, name):
        self.calls.append(name)
        if name in self.failures:
            raise RuntimeError(name)

    def preflight(self):
        self.step("preflight")

    def write_candidate(self):
        self.step("write_candidate")

    def verify_candidate(self):
        self.step("verify_candidate")

    def qualify_candidate(self):
        self.step("qualify_candidate")

    def write_rollback(self):
        self.step("write_rollback")

    def verify_rollback(self):
        self.step("verify_rollback")

    def qualify_rollback(self):
        self.step("qualify_rollback")


CANDIDATE = ["preflight", "write_candidate", "verify_candidate", "qualify_candidate"]
ROLLBACK = ["write_rollback", "verify_rollback", "qualify_rollback"]


def test_success():
    backend = FakeBackend()
    deploy(backend)
    assert backend.calls == CANDIDATE


def test_preflight_denial_never_writes():
    backend = FakeBackend("preflight")
    with pytest.raises(RuntimeError, match="preflight"):
        deploy(backend)
    assert backend.calls == ["preflight"]


@pytest.mark.parametrize("failure", CANDIDATE[1:])
def test_candidate_failure_requires_exact_rollback(failure):
    backend = FakeBackend(failure)
    with pytest.raises(CandidateRejected):
        deploy(backend)
    assert backend.calls == CANDIDATE[: CANDIDATE.index(failure) + 1] + ROLLBACK


@pytest.mark.parametrize("failure", ROLLBACK)
def test_failed_rollback_is_terminal(failure):
    backend = FakeBackend("verify_candidate", failure)
    with pytest.raises(RollbackUnconfirmed):
        deploy(backend)
    assert backend.calls == CANDIDATE[:3] + ROLLBACK[: ROLLBACK.index(failure) + 1]
