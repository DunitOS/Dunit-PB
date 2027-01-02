import importlib.util
from pathlib import Path
import ssl
import tempfile
from email.message import Message
from unittest import mock
import unittest
spec=importlib.util.spec_from_file_location("capture",Path(__file__).with_name("capture_public_source_tls.py"))
capture=importlib.util.module_from_spec(spec);spec.loader.exec_module(capture)
TARGET=capture.ASSET_PREFIX+"00000000-1111-2222-3333-444444444444?sp=r&sig=test%3D&jwt=fixture"
class PolicyTests(unittest.TestCase):
    def test_exact_native_path(self):
        self.assertEqual(capture.redirect_path(TARGET),TARGET.removeprefix("https://"+capture.ASSETS))
    def test_refused(self):
        for v in [TARGET.replace("https://","http://"),TARGET.replace(".com",".com.invalid"),TARGET.replace(".com",".com:443"),TARGET.replace(".com",".com@evil.invalid"),TARGET.replace("release-assets","objects"),TARGET.replace("1511547130","1229935469"),TARGET.replace("asset/","asset/%2e%2e/"),TARGET.replace("fixture","%xx"),TARGET+"#fragment",TARGET+"a"*4096,TARGET.replace("00000000","AAAA0000"),TARGET.split("?")[0]+ "?",TARGET+"\n",TARGET.replace("fixture","bad?query")]:
            with self.subTest(v=v), self.assertRaises(ValueError):
                capture.redirect_path(v)
    def test_real_ca_verification_and_tls13(self):
        ctx=capture.verified_context()
        self.assertEqual(ctx.verify_mode,ssl.CERT_REQUIRED);self.assertTrue(ctx.check_hostname)
        self.assertEqual(ctx.minimum_version,ssl.TLSVersion.TLSv1_3)
        self.assertEqual(ctx.maximum_version,ssl.TLSVersion.TLSv1_3)
class TransferTests(unittest.TestCase):
    def responses(self, data, location=TARGET):
        first=mock.Mock();r=mock.Mock(status=302);r.headers=Message();r.headers["Location"]=location;first.getresponse.return_value=r
        second=mock.Mock();r=mock.Mock(status=200);r.headers=Message();r.headers["Content-Length"]=str(len(data));r.read.return_value=data;second.getresponse.return_value=r
        return first,second
    def test_exact_source_and_ephemeral_location_not_persisted(self):
        body=b"reviewed-source";first,second=self.responses(body)
        with tempfile.TemporaryDirectory() as tmp, mock.patch.object(capture,"connect",side_effect=[(first,b"leaf-first"),(second,b"leaf-second")]), mock.patch.object(capture,"SOURCE_BYTES",len(body)), mock.patch.object(capture,"SOURCE_SHA",capture.digest(body)):
            result=capture.get_source(Path(tmp));self.assertEqual(result["source_sha256"],capture.digest(body))
            self.assertNotIn("fixture",repr(result));self.assertEqual(len(list(Path(tmp).iterdir())),2)
            self.assertEqual(second.request.call_args.args[1],capture.redirect_path(TARGET))
            self.assertTrue(first.close.called and second.close.called)
    def test_tampered_body_and_bad_redirect_refuse_before_receipt(self):
        body=b"reviewed-source";first,second=self.responses(body)
        with tempfile.TemporaryDirectory() as tmp, mock.patch.object(capture,"connect",side_effect=[(first,b"leaf-first"),(second,b"leaf-second")]), mock.patch.object(capture,"SOURCE_BYTES",len(body)), mock.patch.object(capture,"SOURCE_SHA","0"*64):
            with self.assertRaises(RuntimeError):capture.get_source(Path(tmp))
            self.assertEqual(list(Path(tmp).iterdir()),[])
        first,_=self.responses(body,TARGET.replace(".com",".com.invalid"))
        with tempfile.TemporaryDirectory() as tmp,mock.patch.object(capture,"connect",return_value=(first,b"leaf")) as connect:
            with self.assertRaises(ValueError):capture.get_source(Path(tmp))
            self.assertEqual(connect.call_count,1);self.assertEqual(list(Path(tmp).iterdir()),[])
if __name__=="__main__":unittest.main()
