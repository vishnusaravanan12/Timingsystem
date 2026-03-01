import 'dart:convert' as cnv;
import 'package:http/http.dart' as http;
import '../model/userdatamodel.dart';

class ApiService {
  final String apiUrl = "https://api.xift.in:4664/api/xi-timer/all";
  Future<FetchUserData> getDataFromAPI() async {
    final response = await http.get(Uri.parse(apiUrl));

    if (response.statusCode == 200) {
      return FetchUserData.fromJson(cnv.jsonDecode(response.body));
    } else {
      throw Exception('Failed to load');
    }
  }
}
