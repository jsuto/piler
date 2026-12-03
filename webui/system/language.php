<?php

class Language {
   public $data = array();


   public function __construct () {
      global $langs;

      $lang = '';
      $session = Registry::get('session');

      if($session->get("lang")) {
         $file = DIR_LANGUAGE . $session->get("lang") . '/messages.php';
         if(defined('LANG')) {}
         else {
            define('LANG', $session->get("lang"));
         }
      }
      else {
         $pref_langs = $this->get_preferred_languages();

         foreach($pref_langs as $k => $v) {
            $v = self::from_browser_tag($v);
            if(is_array($langs) && in_array($v, $langs)) {
               $lang = $v;
               define('LANG', $lang);
               break;
            }
         }

         if($lang == '') { $lang = DEFAULT_LANG; }

         $session->set("lang", $lang);

         $file = DIR_LANGUAGE . $lang . '/messages.php';
      }

      if(file_exists($file)) {
         $_ = array();

         require($file);

         $this->data = array_merge($this->data, $_);
      }
      else {
         exit('Error: Could not load language ' . $file . '!');
      }

   }


   /*
    * Browsers send Chinese as zh, zh-CN, zh-TW, zh-Hans-CN etc., but the
    * translations are named cn (simplified) and tw (traditional). Czech is
    * sent as cs or cs-CZ, but the translation is named cz. Other tags are
    * returned unchanged.
    */
   public static function from_browser_tag($tag = '') {
      $t = strtolower(trim($tag));

      if($t == 'cs' || strncmp($t, 'cs-', 3) == 0) {
         return 'cz';
      }

      if($t == 'zh' || strncmp($t, 'zh-', 3) == 0) {
         return preg_match('/^zh-(.*-)?(hant|tw|hk|mo)(-|$)/', $t) ? 'tw' : 'cn';
      }

      return $tag;
   }


   private function get_preferred_languages() {
      $langs = array();

      if(isset($_SERVER['HTTP_ACCEPT_LANGUAGE'])) {

         $l = explode(";", $_SERVER['HTTP_ACCEPT_LANGUAGE']);

         foreach($l as $k => $v) {

            $a = explode(",", $v);

            if(isset($a[0]) && substr($a[0], 0, 2) != 'q=') {
               array_push($langs, $a[0]);
            }
            if(isset($a[1])) { array_push($langs, $a[1]); }
         }
      }

      array_push($langs, DEFAULT_LANG);

      return $langs;
   }


   public function get($key) {
      return (isset($this->data[$key]) ? $this->data[$key] : $key);
   }


}
