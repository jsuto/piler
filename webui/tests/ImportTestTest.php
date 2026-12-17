<?php

use PHPUnit\Framework\TestCase;

require_once dirname(dirname(__FILE__)) . '/system/registry.php';
require_once dirname(dirname(__FILE__)) . '/system/controller.php';
require_once dirname(dirname(__FILE__)) . '/controller/import/test.php';

final class ImportTestTest extends TestCase {

   private function runImportTest($admin_user, $post) {
      chdir(dirname(dirname(__FILE__)));

      $language = new stdClass();
      $language->data = array(
         'text_you_are_not_admin' => 'NOTADMINMARKER',
         'text_connection_ok' => 'CONNECTIONOKMARKER',
         'text_connection_failed' => 'CONNECTIONFAILEDMARKER',
         'text_login_failed' => 'LOGINFAILEDMARKER',
         'text_error' => 'ERRORMARKER',
      );
      Registry::set('language', $language);
      Registry::set('admin_user', $admin_user);

      $request = new stdClass();
      $request->post = $post;
      $request->get = array();
      $request->server = array('REQUEST_METHOD' => 'POST');
      Registry::set('request', $request);

      $controller = new ControllerImportTest();

      ob_start();
      $controller->index();
      return ob_get_clean();
   }

   public function testNonAdminCannotRunConnectionTest() {
      $out = $this->runImportTest(0, array(
         'type' => 'pop3',
         'server' => '127.0.0.1',
         'username' => 'alice@example.com',
         'password' => 'guess1',
      ));

      $this->assertStringContainsString('NOTADMINMARKER', $out);
      $this->assertStringNotContainsString('CONNECTIONOKMARKER', $out);
      $this->assertStringNotContainsString('CONNECTIONFAILEDMARKER', $out);
      $this->assertStringNotContainsString('LOGINFAILEDMARKER', $out);
   }

   public function testAdminPassesGate() {
      $out = $this->runImportTest(1, array('type' => 'bogus'));

      $this->assertStringContainsString('ERRORMARKER', $out);
      $this->assertStringNotContainsString('NOTADMINMARKER', $out);
   }
}
