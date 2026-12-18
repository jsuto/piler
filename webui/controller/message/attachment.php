<?php


class ControllerMessageAttachment extends Controller {

   public function index(){

      $this->id = "content";
      $this->template = "message/headers.tpl";
      $this->layout = "common/layout-empty";

      $request = Registry::get('request');
      $db = Registry::get('db');

      $this->load->model('search/search');
      $this->load->model('search/message');

      $this->document->title = $this->data['text_message'];

      $this->data['id'] = @$this->request->get['id'];

      $messageid = 0;

      if(!verify_piler_id($this->data['id'])) {
         AUDIT(ACTION_UNKNOWN, '', '', $this->data['id'], 'unknown id: ' . $this->data['id']);
         die("invalid id: " . $this->data['id']);
      }

      $this->data['attachment'] = $this->model_search_message->get_attachment_by_id($this->data['id']);

      if(!isset($this->data['attachment']['filename'])) {
         die("invalid filename");
      }


      $messageid = $this->model_search_message->get_id_by_piler_id($this->data['attachment']['piler_id']);

      // Inline image previews are not attachment downloads: don't pollute the
      // audit trail with one ACTION_DOWNLOAD_ATTACHMENT per embedded image.
      if(!isset($_GET['inline'])) {
         AUDIT(ACTION_DOWNLOAD_ATTACHMENT, '', '', $messageid, $this->data['id']);
      }

      $data = $this->data['attachment']['attachment'];

      // Serve images inline (?inline=1) instead of as an attachment download
      if(isset($_GET['inline'])) {
         $mime = "";
         if(substr($data,0,8) === "\x89PNG\r\n\x1a\n") $mime = "image/png";
         elseif(substr($data,0,3) === "\xff\xd8\xff") $mime = "image/jpeg";
         elseif(substr($data,0,6) === "GIF87a" || substr($data,0,6) === "GIF89a") $mime = "image/gif";
         elseif(substr($data,0,4) === "RIFF" && substr($data,8,4) === "WEBP") $mime = "image/webp";

         if($mime !== "") {
            // 'private, no-store': these URLs are permission-checked, so a
            // shared cache (reverse proxy, CDN) must not serve the image to
            // another client that skipped the check.
            header("Cache-Control: private, no-store");
            header("Pragma: no-cache");
            header("Content-Type: " . $mime);
            header("Content-Disposition: inline");
            header("X-Content-Type-Options: nosniff");
            print $data;
            exit;
         }
      }

      header("Cache-Control: public, must-revalidate");
      header("Pragma: no-cache");
      header("Content-Type: application/octet-stream");
      header("Content-Disposition: attachment; filename=\"" . $this->data['attachment']['filename'] . "\"");
      header("Content-Transfer-Encoding: binary\n");

      print $this->data['attachment']['attachment'];


      exit;
   }


}

?>
