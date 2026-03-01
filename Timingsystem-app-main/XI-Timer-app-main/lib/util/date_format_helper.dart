import 'package:intl/intl.dart';

String formatDateddmmyy(DateTime date) {
  return DateFormat('dd-MM-yy').format(date);
}
