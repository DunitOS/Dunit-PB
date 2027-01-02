#!/usr/bin/env python3
"""Synthetic harness regression checks; never count these as guest network evidence."""
import hashlib
from pathlib import Path
import tempfile
import unittest
import native_public_https_review as review

def synthetic(positive):
    # Synthetic proof-token test only. The real harness obtains full native
    # logs from qemu_test, never from this function.
    markers = [review.VOLATILE, " trusted=ready source=fixture", review.READY,
               "[INIT] netd: network grant delivered", "[INIT] netd: spawn pid=21",
               review.DHCP, review.REQUEST, review.ADMIT, review.GRANT, review.SPAWN+"22"]
    if positive:
        markers += [review.REDIRECT, review.FETCH, "[WAIT] pid=22 kind=0 code=0",
                    review.RESULT, review.DONE, review.VERIFY,review.REPEAT]
    else:
        markers += [review.DENY, "[WAIT] pid=22 kind=0 code=1", review.RESULT, review.DENY_CLI, review.NO_SOURCE]
    markers += [review.DMA_RETIRED, "[WAIT] pid=21 kind=0 code=-9", review.STOP, review.INIT_EXIT, review.CLEAN]
    return "\r\n".join(markers)+"\r\n"

class HarnessTests(unittest.TestCase):
    def assert_rejected(self, text, positive):
        with self.assertRaises((ValueError, AttributeError)):
            review.verify_serial(text, positive)

    def test_dcrt_len_magic_checksum(self):
        der = bytes(range(1,14))
        raw = review.dcrt(der)
        self.assertEqual(raw[:28].hex(),"4443525401000000010000000100000000000000010000000d000000")
        self.assertEqual(raw[28:-32],der)
        self.assertEqual(raw[-32:],hashlib.sha256(raw[:-32]).digest())
        self.assertEqual(len(review.dcrt(b"\0"*1391)),1451)

    def test_positive_contract(self):
        proof=review.verify_serial(synthetic(True),True)
        self.assertEqual((proof["worker_pid"],proof["netd_pid"],proof["worker_exit"]),(22,21,0))
        self.assertEqual(proof["verified_source_bytes"],810029)
        self.assertEqual(proof["redirects"],1)
        self.assertFalse(proof["unrelated_ca_refused"])

    def test_negative_contract(self):
        proof=review.verify_serial(synthetic(False),False)
        self.assertEqual(proof["verified_source_bytes"],0)
        self.assertNotEqual(proof["worker_exit"],0)
        self.assertTrue(proof["unrelated_ca_refused"])
        self.assertEqual(proof["redirects"],0)

    def test_generic_negative_timeout_not_success(self):
        self.assert_rejected(synthetic(False).replace(review.DENY,"TLS error (Timeout)"),False)
        self.assert_rejected(synthetic(False).replace(review.DENY_CLI,"pbc: requested HTTPS source fetch timed out"),False)

    def test_missing_and_duplicate_retirement(self):
        serial=synthetic(True)
        for token in ("[WAIT] pid=22 kind=0 code=0","[WAIT] pid=21 kind=0 code=-9",review.DMA_RETIRED,
                      review.INIT_EXIT, review.CLEAN):
            self.assert_rejected(serial.replace(token,""),True)
            if token.startswith("[WAIT]"):
                self.assert_rejected(serial.replace(token,token+"\r\n"+token),True)

    def test_duplicate_grant_or_redirect_rejected(self):
        for token in (review.ADMIT,review.GRANT,review.REDIRECT,review.RESULT,review.NETD_GRANT,review.NETD_SPAWN):
            self.assert_rejected(synthetic(True).replace(token,token+"\r\n"+token),True)

    def test_wrong_exit_and_identity_rejected(self):
        self.assert_rejected(synthetic(True).replace("pid=22 kind=0 code=0","pid=22 kind=0 code=1"),True)
        self.assert_rejected(synthetic(False).replace("pid=22 kind=0 code=1","pid=22 kind=0 code=0"),False)
        self.assert_rejected(synthetic(True).replace("pid=22 kind=0 code=0","pid=23 kind=0 code=0"),True)
        self.assert_rejected(synthetic(False).replace("pid=22 kind=0 code=1","pid=22 kind=1 code=1"),False)
        self.assert_rejected(synthetic(True).replace("pid=21 kind=0 code=-9","pid=21 kind=1 code=-9"),True)
        self.assert_rejected(synthetic(True).replace("pid=21 kind=0 code=-9","pid=21 kind=0 code=0"),True)

    def test_reorder_grant_result_reap_rejected(self):
        serial=synthetic(True)
        token="[WAIT] pid=22 kind=0 code=0"
        self.assert_rejected(serial.replace(token,"").replace(review.RESULT,review.RESULT+"\r\n"+token),True)
        self.assert_rejected(serial.replace(review.DMA_RETIRED,"").replace(review.STOP,review.STOP+"\r\n"+review.DMA_RETIRED),True)
        self.assert_rejected(serial.replace(review.DMA_RETIRED,"").replace(review.VERIFY,review.DMA_RETIRED+"\r\n"+review.VERIFY),True)
        self.assert_rejected(serial.replace(review.GRANT,"").replace(review.SPAWN+"22",review.SPAWN+"22\r\n"+review.GRANT),True)

    def test_forbidden_activation_or_negative_leak(self):
        for token in ("[PANIC]","Persistent filesystem mounted at /persist","[USER-FAULT]", "network grant failed", review.DENY):
            self.assert_rejected(synthetic(True)+token,True)
        for token in (review.REDIRECT,review.DONE,review.FETCH):
            self.assert_rejected(synthetic(False)+token,False)

    def test_actual_cli_actions_and_fixed_network(self):
        good,bad=review.marker_plan(True),review.marker_plan(False)
        get_cmd=lambda plan:[a["type_text"] for a in plan["run"]["actions"] if "type_text" in a]
        self.assertEqual(get_cmd(good),["pbc --fetch-source bzip2",
                         "pbc --verify-source bzip2 /tmp/pbc-net-inbox/bzip2-source.tar.gz",
                         "pbc --fetch-source bzip2","exit"])
        self.assertEqual(get_cmd(bad),get_cmd(good)[:-2]+["exit"])
        self.assertTrue(good["run"]["trusted_entropy"])
        self.assertTrue(bad["run"]["trusted_entropy"])
        self.assertEqual(set(good["run"]),{"ready_marker","actions","trusted_entropy"})
        argv=review.qemu_argv(Path("/os"),Path("/private.iso"),Path("/temp/lane"),Path("/temp/markers"))
        self.assertIn("--qemu-arg=user,id=pbc-public",argv)
        self.assertIn("--qemu-arg=e1000,netdev=pbc-public",argv)
        for text in ("--disk","--scratch-disk","--build","--net-test","hostfwd","proxy"):
            self.assertFalse(any(text in part for part in argv))

    def test_signed_parameters_are_withheld(self):
        with tempfile.TemporaryDirectory() as tmp:
            src,dst=Path(tmp)/"raw",Path(tmp)/"safe"
            src.mkdir();dst.mkdir()
            (src/"qemu-serial.full.log").write_bytes(b"fixture release-assets.githubusercontent.com/path?token=fixture")
            (src/"result.json").write_text('{"ok": false}')
            (src/"unapproved-image.bin").write_bytes(b"not evidence")
            self.assertFalse(review.retain_safe(src,dst))
            self.assertFalse((dst/"qemu-serial.full.log").exists())
            self.assertFalse((dst/"unapproved-image.bin").exists())
            self.assertTrue((dst/"qemu-serial.full.log.withheld").exists())
            self.assertTrue((dst/"result.json").exists())
            self.assertTrue(review.SENSITIVE.search(b"fixture?sig=a"))
            self.assertFalse(review.SENSITIVE.search(review.ROUTE))

    def test_pin_bad_extent_and_digest(self):
        self.assertEqual(review.pinned(b"ok",2,review.sha(b"ok")),b"ok")
        for size,digest in ((3,review.sha(b"ok")),(2,review.sha(b"no"))):
            with self.assertRaises(ValueError):
                review.pinned(b"ok",size,digest)

if __name__=="__main__":
    unittest.main(verbosity=2)
