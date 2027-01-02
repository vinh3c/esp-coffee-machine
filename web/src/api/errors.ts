/** What the user reads for each error code of the board. */
const TEXTS: Record<string, string> = {
  release_not_found: 'Không tìm thấy file firmware của bo này trong bản phát hành.',
  download_failed: 'Không tải được từ GitHub. Kiểm tra Internet rồi thử lại.',
  release_changed: 'Bản phát hành vừa thay đổi. Hãy kiểm tra lại.',
  invalid_image: 'File không phải firmware hợp lệ của máy này.',
  upload_failed: 'Tải file lên bị gián đoạn.',
  flash_failed: 'Không ghi được bộ nhớ flash.',
  out_of_memory: 'Máy không đủ bộ nhớ. Khởi động lại rồi thử lại.',
  busy: 'Máy đang bận. Thử lại sau vài giây.',
  wrong_password: 'Sai mật khẩu Wi-Fi.',
  not_found: 'Không thấy mạng này. Máy chỉ dùng được Wi-Fi 2.4 GHz.',
  unsupported_security: 'Kiểu bảo mật của mạng này không được hỗ trợ (cần WPA2 trở lên).',
  failed: 'Không kết nối được Wi-Fi này.',
  invalid: 'Thông tin chưa hợp lệ. Mật khẩu Wi-Fi cần 8–64 ký tự.',
  password: 'Sai mật khẩu trang web.',
  invalid_name: 'Tên chưa hợp lệ. Chỉ dùng chữ thường không dấu, số, dấu gạch ngang ở giữa, tối đa 27 ký tự.',
  invalid_password: 'Mật khẩu trang web cần 8–32 ký tự, không dấu, không khoảng trắng, hoặc để trống.',
};

/** An error code sent by the board, with the rest of its answer. */
export class BoardError extends Error {
  constructor(readonly code: string, readonly answer: Record<string, string> = {}) {
    super(code);
  }
}

export const describeCode = (code: string) => TEXTS[code] ?? 'Có lỗi xảy ra. Thử lại sau.';

/** Anything other than a known code means that the board did not answer. */
export const isUnreachable = (error: unknown) => !(error instanceof BoardError && error.code in TEXTS);

export const describeError = (error: unknown) =>
  isUnreachable(error) ? 'Không liên lạc được với máy. Thử lại sau.' : describeCode((error as BoardError).code);
