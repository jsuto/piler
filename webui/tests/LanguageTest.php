<?php

use PHPUnit\Framework\Attributes\DataProvider;
use PHPUnit\Framework\TestCase;

require_once dirname(dirname(__FILE__)) . '/system/language.php';

final class LanguageTest extends TestCase
{
   public static function providerBrowserTags() {
      return [
         ['zh', 'cn'],
         ['zh-CN', 'cn'],
         ['zh-cn', 'cn'],
         ['zh-SG', 'cn'],
         ['zh-Hans', 'cn'],
         ['zh-Hans-CN', 'cn'],
         ['zh-TW', 'tw'],
         ['zh-tw', 'tw'],
         ['zh-HK', 'tw'],
         ['zh-MO', 'tw'],
         ['zh-Hant', 'tw'],
         ['zh-Hant-TW', 'tw'],
         ['cs', 'cz'],
         ['cs-CZ', 'cz'],
         ['CS-cz', 'cz'],
         ['csb', 'csb'],
         ['de', 'de'],
         ['de-DE', 'de-DE'],
         ['en', 'en'],
         ['zhx', 'zhx'],
      ];
   }

   #[DataProvider('providerBrowserTags')]
   public function test_from_browser_tag($tag, $expected) {
      $this->assertSame($expected, Language::from_browser_tag($tag));
   }
}
