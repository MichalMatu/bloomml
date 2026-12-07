"""Bounded RF lab deployment transaction, independent of device transport.

A backend must enforce registered target/exclusive access and exact artifact
admission before every operation. This module has no physical I/O.
"""

from typing import Protocol


class DeploymentBackend(Protocol):
    def preflight(self) -> None: ...
    def write_candidate(self) -> None: ...
    def verify_candidate(self) -> None: ...
    def qualify_candidate(self) -> None: ...
    def write_rollback(self) -> None: ...
    def verify_rollback(self) -> None: ...
    def qualify_rollback(self) -> None: ...


class RollbackUnconfirmed(RuntimeError):
    """Stop: recovery cannot be verified; maintain physical isolation."""


class CandidateRejected(RuntimeError):
    """Candidate failed; previous image restored and qualified."""


def deploy(backend: DeploymentBackend) -> None:
    # Failed admission must NEVER start a write or an unnecessary rollback.
    backend.preflight()
    try:
        # Even a failed write may have partially modified the application.
        backend.write_candidate()
        backend.verify_candidate()
        backend.qualify_candidate()
    except Exception as candidate_error:
        try:
            backend.write_rollback()
            backend.verify_rollback()
            backend.qualify_rollback()
        except Exception as rollback_error:
            raise RollbackUnconfirmed(
                "rollback not verified; keep outputs isolated"
            ) from rollback_error
        raise CandidateRejected("candidate rejected; exact rollback verified") from candidate_error
